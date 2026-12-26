// Comprehensive unit tests for cap:css Typed Math AST & `calc-size()` Engine (lib/css/mathAst.cp)
// Covers WPT `css-values/animations/calc-interpolation.html`,
// `css-values/calc-size/animation/*`, `calc-size-parsing.html`, `calc-size-typed-om.html`,
// dimensional safety, nested flattening, pixel evaluation, and 0-byte leak verification.

const std = @import("std");
import { test, expect, expectError } from "cap:test";
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    CSS_MATH_AST_MAX_DEPTH,
    CSS_MATH_AST_MAX_CALC_SIZE_DEPTH,
    CssMathAstError,
    CssMathDimension,
    CssMathUnit,
    CssMathTerm,
    CssMathEvalContext,
    CssMathParseOptions,
    CssMathSerializeOptions,
    CssMathInterpOptions,
    CssMathAst,
    CssCalcSizeBasisKind,
    CssCalcSizeExpr,
    parseCssMathAst,
    simplifyCssMathString,
    interpolateCalcExpr,
    interpolateCalcExprWithOptions,
    interpolateCalcString,
    interpolateCalcStringWithOptions,
    parseCalcSize,
    parseCalcSizeStrict,
    isValidCalcSizeSyntax,
    flattenCalcSize,
    normalizeCalcSizeString,
    canInterpolateCalcSize,
    interpolateCalcSize,
    evaluateCalcSizePx,
    evaluateCalcSizePxWithContext,
} from "cap:css";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const d = if (a >= b) a - b else b - a;
    return d <= eps;
}

test("cssMathTypedAst: full dimension & unit canonicalization and algebra", () => {
    const alloc = std.testing.allocator;

    // 绝对长度折算到 px: 1in (96) + 2pc (32) + 12pt (16) = 144px
    const s_len = simplifyCssMathString(alloc, "calc(1in + 2pc + 12pt)")?;
    expect(s_len.asSlice()).toEqual("144px");

    const s_metric = simplifyCssMathString(alloc, "calc(2.54cm + 25.4mm)")?;
    expect(s_metric.asSlice()).toEqual("192px");

    // 角度折算到 deg: 0.5turn (180) + 100grad (90) + 90deg = 360deg
    const s_ang = simplifyCssMathString(alloc, "calc(0.5turn + 100grad + 90deg)")?;
    expect(s_ang.asSlice()).toEqual("360deg");

    const s_rad = simplifyCssMathString(alloc, "calc(3.141592653589793rad)")?;
    expect(s_rad.asSlice()).toEqual("180deg");

    // 时间折算到 s: 1s + 500ms = 1.5s
    const s_time = simplifyCssMathString(alloc, "calc(1s + 500ms)")?;
    expect(s_time.asSlice()).toEqual("1.5s");

    // 频率折算到 Hz: 2kHz + 500Hz = 2500Hz
    const s_freq = simplifyCssMathString(alloc, "calc(2kHz + 500Hz)")?;
    expect(s_freq.asSlice()).toEqual("2500Hz");

    // 分辨率折算到 dppx: 96dpi (1) + 2x (2) + 1dppx = 4dppx
    const s_res = simplifyCssMathString(alloc, "calc(96dpi + 2x + 1dppx)")?;
    expect(s_res.asSlice()).toEqual("4dppx");

    // 弹性网格单位 fr
    const s_flex = simplifyCssMathString(alloc, "calc(1.5fr + 2.5fr)")?;
    expect(s_flex.asSlice()).toEqual("4fr");

    // 标量乘除分配律 + CSS Values 4 §10.8.1 规范排序 (% 在 px 之前)
    const s_dist = simplifyCssMathString(alloc, "calc(2 * (10px + 20%))")?;
    expect(s_dist.asSlice()).toEqual("calc(40% + 20px)");

    const s_div = simplifyCssMathString(alloc, "calc((50% - 20px) / 2)")?;
    expect(s_div.asSlice()).toEqual("calc(25% - 10px)");

    // 相对长度单位全部保留并按字母序规范化排序 (ch < em < px < rem < svw < vw)
    const s_rel = simplifyCssMathString(alloc, "calc(10vw + 2em + 1rem + 3svw + 4ch + 8px)")?;
    expect(s_rel.asSlice()).toEqual("calc(4ch + 2em + 8px + 1rem + 3svw + 10vw)");

    // 常量数学函数静态折叠
    const s_min = simplifyCssMathString(alloc, "min(30px, 2in)")?;
    expect(s_min.asSlice()).toEqual("30px");

    const s_max = simplifyCssMathString(alloc, "max(1s, 1500ms)")?;
    expect(s_max.asSlice()).toEqual("1.5s");

    const s_clamp = simplifyCssMathString(alloc, "clamp(10px, 25px, 100px)")?;
    expect(s_clamp.asSlice()).toEqual("25px");

    const s_round = simplifyCssMathString(alloc, "round(up, 12px, 5px)")?;
    expect(s_round.asSlice()).toEqual("15px");

    const s_mod = simplifyCssMathString(alloc, "mod(-18px, 5px)")?;
    expect(s_mod.asSlice()).toEqual("2px");

    const s_rem = simplifyCssMathString(alloc, "rem(-18px, 5px)")?;
    expect(s_rem.asSlice()).toEqual("-3px");

    const s_abs = simplifyCssMathString(alloc, "abs(-42px)")?;
    expect(s_abs.asSlice()).toEqual("42px");

    const s_trig = simplifyCssMathString(alloc, "calc(sin(90deg) + cos(0.5turn) + pow(2, 3) + sqrt(9))")?;
    expect(s_trig.asSlice()).toEqual("11");

    const s_hypot = simplifyCssMathString(alloc, "hypot(3px, 4px)")?;
    expect(s_hypot.asSlice()).toEqual("5px");

    // 异质单位 min() 保留结构化 AST 并可按上下文求值
    const ast_min = parseCssMathAst(alloc, "min(50%, 100px)")?;
    const ser_min = ast_min.serialize(alloc)?;
    expect(ser_min.asSlice()).toEqual("min(50%, 100px)");
    expect(approxEq(ast_min.evalPx(CssMathEvalContext{ percent_base_px: 160.0 })?, 80.0, 1e-6)).toBe(true);
    expect(approxEq(ast_min.evalPx(CssMathEvalContext{ percent_base_px: 300.0 })?, 100.0, 1e-6)).toBe(true);
});

test("cssMathTypedAst: dimensional safety and error guards", () => {
    const alloc = std.testing.allocator;

    // 非法维度混加
    expectError(parseCssMathAst(alloc, "calc(10px + 5)"), CssMathAstError.IncompatibleDimensions);
    expectError(parseCssMathAst(alloc, "calc(10px + 45deg)"), CssMathAstError.IncompatibleDimensions);
    expectError(parseCssMathAst(alloc, "calc(1s + 20px)"), CssMathAstError.IncompatibleDimensions);
    expectError(parseCssMathAst(alloc, "calc(1fr + 10px)"), CssMathAstError.IncompatibleDimensions);

    // 非法维度相乘 / 相除
    expectError(parseCssMathAst(alloc, "calc(10px * 20px)"), CssMathAstError.IncompatibleDimensions);
    expectError(parseCssMathAst(alloc, "calc(10 / 2px)"), CssMathAstError.IncompatibleDimensions);

    // 除零报错校验
    expectError(parseCssMathAst(alloc, "calc(10px / 0)"), CssMathAstError.DivisionByZero);
    expectError(parseCssMathAst(alloc, "mod(10px, 0px)"), CssMathAstError.DivisionByZero);
    expectError(parseCssMathAst(alloc, "round(up, 10px, 0px)"), CssMathAstError.DivisionByZero);

    // 未知单位与非 calc-size 上下文禁用 size 关键字
    expectError(parseCssMathAst(alloc, "10bogus"), CssMathAstError.UnknownUnit);
    expectError(parseCssMathAst(alloc, "calc(size + 10px)"), CssMathAstError.SizeKeywordNotAllowed);

    // 数学定义域错误
    expectError(parseCssMathAst(alloc, "sqrt(-4)"), CssMathAstError.DomainError);
    expectError(parseCssMathAst(alloc, "asin(1.5)"), CssMathAstError.DomainError);
    expectError(parseCssMathAst(alloc, "log(0)"), CssMathAstError.DomainError);
});

test("cssMathTypedAst: WPT calc-interpolation.html (length + %, relative units, extrapolation)", () => {
    const alloc = std.testing.allocator;

    // WPT: from 'calc(50% - 25px)', to 'calc(100% - 10px)', container width = 50px
    const ps: [7]f64 = [-0.25, 0.0, 0.25, 0.5, 0.75, 1.0, 1.25];
    const exp_px: [7]f64 = [-10.0, 0.0, 10.0, 20.0, 30.0, 40.0, 50.0];
    const f_ast = parseCssMathAst(alloc, "calc(50% - 25px)")?;
    const t_ast = parseCssMathAst(alloc, "calc(100% - 10px)")?;
    for (i of 0..7) {
        const res = interpolateCalcExpr(alloc, &f_ast, &t_ast, ps[i])?;
        const px = res.evalPx(CssMathEvalContext{ percent_base_px: 50.0 })?;
        expect(approxEq(px, exp_px[i], 1e-6)).toBe(true);
    }

    const s_mid = interpolateCalcString(alloc, "calc(50% - 25px)", "calc(100% - 10px)", 0.5)?;
    expect(s_mid.asSlice()).toEqual("calc(75% - 17.5px)");

    const s_neg = interpolateCalcString(alloc, "calc(50% - 25px)", "calc(100% - 10px)", -0.25)?;
    expect(s_neg.asSlice()).toEqual("calc(37.5% - 28.75px)");

    const s_over = interpolateCalcString(alloc, "calc(50% - 25px)", "calc(100% - 10px)", 1.25)?;
    expect(s_over.asSlice()).toEqual("calc(112.5% - 6.25px)");

    // WPT: from '0%', to '100px' (preserve_zero_terms = true for computed-value mixed-unit serialization)
    const z_opts = CssMathInterpOptions{ preserve_zero_terms: true };
    const z0 = interpolateCalcStringWithOptions(alloc, "0%", "100px", 0.0, z_opts)?;
    expect(z0.discrete).toBe(false);
    expect(z0.serialized.asSlice()).toEqual("0%");

    const z25 = interpolateCalcStringWithOptions(alloc, "0%", "100px", 0.25, z_opts)?;
    expect(z25.serialized.asSlice()).toEqual("calc(0% + 25px)");

    const z_neg = interpolateCalcStringWithOptions(alloc, "0%", "100px", -0.25, z_opts)?;
    expect(z_neg.serialized.asSlice()).toEqual("calc(0% - 25px)");

    const z125 = interpolateCalcStringWithOptions(alloc, "0%", "100px", 1.25, z_opts)?;
    expect(z125.serialized.asSlice()).toEqual("calc(0% + 125px)");

    // WPT: from '0em', to '100px' -> 单一项不包裹多余 calc()
    const e50 = interpolateCalcString(alloc, "0em", "100px", 0.5)?;
    expect(e50.asSlice()).toEqual("50px");
    const e_neg = interpolateCalcString(alloc, "0em", "100px", -0.25)?;
    expect(e_neg.asSlice()).toEqual("-25px");

    // 相对单位 em / rem / vw 保留且按字母序合并
    const rel_em = interpolateCalcString(alloc, "2em", "100px", 0.5)?;
    expect(rel_em.asSlice()).toEqual("calc(1em + 50px)");
    const rel_vw = interpolateCalcString(alloc, "10vw", "2rem", 0.5)?;
    expect(rel_vw.asSlice()).toEqual("calc(1rem + 5vw)");

    // 角度与时间单位统一插值（单项无多余 calc()）
    const ang_mid = interpolateCalcString(alloc, "0.5turn", "90deg", 0.5)?;
    expect(ang_mid.asSlice()).toEqual("135deg");
    const time_mid = interpolateCalcString(alloc, "500ms", "1.5s", 0.5)?;
    expect(time_mid.asSlice()).toEqual("1s");

    // 不兼容维度回退 discrete = true
    const disc = interpolateCalcStringWithOptions(alloc, "10px", "45deg", 0.75, CssMathInterpOptions{})?;
    expect(disc.discrete).toBe(true);
    expect(disc.serialized.asSlice()).toEqual("45deg");
});

test("cssMathTypedAst: calc-size 1-arg, 2-arg, syntax validation & Typed OM normalization", () => {
    const alloc = std.testing.allocator;

    // 1 参形式 calc-size(<basis>) 等价于 calc-size(<basis>, size)
    const cs1 = parseCalcSize(alloc, "calc-size(auto)")?;
    expect(cs1.base_kind == .Auto).toBe(true);
    expect(cs1.nestingDepth()).toBe(1);
    const ser1 = cs1.serialize(alloc)?;
    expect(ser1.asSlice()).toEqual("calc-size(auto, size)");

    // 严格 2 参模式拒绝 1 参
    expectError(parseCalcSizeStrict(alloc, "calc-size(auto)", false), CssMathAstError.InvalidArity);
    expectError(parseCalcSize(alloc, "calc-size(any)"), CssMathAstError.InvalidCalcSizeBasis);
    expectError(parseCalcSize(alloc, "calc-size(any, size)"), CssMathAstError.SizeKeywordNotAllowed);
    expectError(parseCalcSize(alloc, "calc-size(0, 0px)"), CssMathAstError.InvalidCalcSizeBasis);
    expectError(parseCalcSize(alloc, "calc-size(0px, 0)"), CssMathAstError.IncompatibleDimensions);
    expectError(parseCalcSize(alloc, "calc-size(any, calc-size(any, 10px))"), CssMathAstError.NestedCalcSizeInExpr);

    // 属性级合法性校验（对齐 WPT calc-size-parsing.html）
    expect(isValidCalcSizeSyntax(alloc, "calc-size(auto, size)", "width", false)).toBe(true);
    expect(isValidCalcSizeSyntax(alloc, "calc-size(auto, size)", "max-width", false)).toBe(false);
    expect(isValidCalcSizeSyntax(alloc, "calc-size(content, size)", "flex-basis", false)).toBe(true);
    expect(isValidCalcSizeSyntax(alloc, "calc-size(content, size)", "width", false)).toBe(false);
    expect(isValidCalcSizeSyntax(alloc, "calc-size(calc-size(any, 30px), size)", "width", false)).toBe(true);
    expect(isValidCalcSizeSyntax(alloc, "calc-size(0px, 0px)", "width", false)).toBe(true);

    // 规范化序列化（对齐 WPT calc-size-parsing.html & calc-size-typed-om.html）
    const n1 = normalizeCalcSizeString(alloc, "calc-size(min-content, size * 2)", null)?;
    expect(n1.asSlice()).toEqual("calc-size(min-content, 2 * size)");

    const n2 = normalizeCalcSizeString(alloc, "calc-size(fit-content, 30px + size / 2)", null)?;
    expect(n2.asSlice()).toEqual("calc-size(fit-content, 30px + (0.5 * size))");

    const n3 = normalizeCalcSizeString(alloc, "calc-size(any, 50px + 30%)", null)?;
    expect(n3.asSlice()).toEqual("calc-size(any, 30% + 50px)");

    const n4 = normalizeCalcSizeString(alloc, "calc-size(calc-size(2in, 30px), 25em)", 16.0)?;
    expect(n4.asSlice()).toEqual("calc-size(calc-size(192px, 30px), 400px)");

    const n5 = normalizeCalcSizeString(alloc, "calc-size(any, min(30px, 2em))", 16.0)?;
    expect(n5.asSlice()).toEqual("calc-size(any, 30px)");
});

test("cssMathTypedAst: nested calc-size(calc-size(...)) flattening (2-level & 3-level)", () => {
    const alloc = std.testing.allocator;

    // 2 层嵌套：calc-size(calc-size(auto, size / 2), size * 2) -> calc-size(auto, size)
    const n2 = parseCalcSize(alloc, "calc-size(calc-size(auto, size / 2), size * 2)")?;
    expect(n2.nestingDepth()).toBe(2);
    const f2 = flattenCalcSize(alloc, &n2)?;
    expect(f2.nestingDepth()).toBe(1);
    const sf2 = f2.serialize(alloc)?;
    expect(sf2.asSlice()).toEqual("calc-size(auto, size)");

    // 2 层含偏移嵌套：calc-size(calc-size(min-content, size + 20px), 2 * size) -> calc-size(min-content, 40px + (2 * size))
    const n2b = parseCalcSize(alloc, "calc-size(calc-size(min-content, size + 20px), 2 * size)")?;
    const f2b = flattenCalcSize(alloc, &n2b)?;
    const sf2b = f2b.serialize(alloc)?;
    expect(sf2b.asSlice()).toEqual("calc-size(min-content, 40px + (2 * size))");

    // 3 层嵌套（WPT calc-size-height-interpolation.html）：
    // calc-size(calc-size(calc-size(auto, size + size / 2 + size / 2), size + size), size / 4 + size / 8 + size / 8)
    // E1 = 2*size, E2 = 4*size, E3 = 0.5*(4*size) = 2*size
    const n3 = parseCalcSize(
        alloc,
        "calc-size(calc-size(calc-size(auto, size + size / 2 + size / 2), size + size), size / 4 + size / 8 + size / 8)",
    )?;
    expect(n3.nestingDepth()).toBe(3);
    const f3 = flattenCalcSize(alloc, &n3)?;
    expect(f3.nestingDepth()).toBe(1);
    const sf3 = f3.serialize(alloc)?;
    expect(sf3.asSlice()).toEqual("calc-size(auto, 2 * size)");
    expect(approxEq(f3.evalPx(CssMathEvalContext{ basis_px: 100.0 })?, 200.0, 1e-6)).toBe(true);
});

test("cssMathTypedAst: WPT calc-size/animation interpolation matrix & expansion rules", () => {
    const alloc = std.testing.allocator;

    // 1. 相同关键词 basis：calc-size(auto, size) <-> calc-size(auto, size * 2)
    const ps: [7]f64 = [-0.25, 0.0, 0.25, 0.5, 0.75, 1.0, 1.25];
    const exp_w: [7]f64 = [150.0, 200.0, 250.0, 300.0, 350.0, 400.0, 450.0];
    for (i of 0..7) {
        const r = interpolateCalcSize(alloc, "calc-size(auto, size)", "calc-size(auto, size * 2)", ps[i], CssMathInterpOptions{})?;
        expect(r.discrete).toBe(false);
        expect(r.expr.base_kind == .Auto).toBe(true);
        const px = r.expr.evalPx(CssMathEvalContext{ basis_px: 200.0 })?;
        expect(approxEq(px, exp_w[i], 1e-6)).toBe(true);
    }

    // 2. `any` 与具体 basis 融合：calc-size(any, 0px) <-> calc-size(auto, size)
    const r_any = interpolateCalcSize(alloc, "calc-size(any, 0px)", "calc-size(auto, size)", 0.5, CssMathInterpOptions{})?;
    expect(r_any.discrete).toBe(false);
    expect(r_any.serialized.asSlice()).toEqual("calc-size(auto, 0px + (0.5 * size))");

    const r_any_compact = interpolateCalcSize(
        alloc,
        "calc-size(any, 0px)",
        "calc-size(auto, size)",
        0.5,
        CssMathInterpOptions{ preserve_zero_terms: false },
    )?;
    expect(r_any_compact.discrete).toBe(false);
    expect(r_any_compact.serialized.asSlice()).toEqual("calc-size(auto, 0.5 * size)");

    // WPT calc-size-interpolation-expansion.html subtest 1: start 'auto', end 'calc-size(any, 0px)', p=0.75（默认选项即匹配）
    const r_exp1 = interpolateCalcSize(alloc, "auto", "calc-size(any, 0px)", 0.75, CssMathInterpOptions{})?;
    expect(r_exp1.discrete).toBe(false);
    expect(r_exp1.serialized.asSlice()).toEqual("calc-size(auto, 0px + (0.25 * size))");

    // WPT calc-size-interpolation-expansion.html subtest 2 (task-capsurf-20261226-css-math-nested-calc-size):
    // 保留嵌套 basis `calc-size(min-content, 20px + size)` 不提前展平！
    const r_nested_sub2 = interpolateCalcSize(
        alloc,
        "0px",
        "calc-size(calc-size(min-content, size + 20px), 2 * size)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_nested_sub2.discrete).toBe(false);
    expect(r_nested_sub2.expr.nestingDepth()).toBe(2);
    expect(r_nested_sub2.serialized.asSlice()).toEqual("calc-size(calc-size(min-content, 20px + size), 0px + (1.5 * size))");
    expect(approxEq(r_nested_sub2.expr.evalPx(CssMathEvalContext{ basis_px: 100.0 })?, 180.0, 1e-6)).toBe(true);

    // 反向（左嵌套、右 0px）同样保留嵌套 basis
    const r_nested_rev = interpolateCalcSize(
        alloc,
        "calc-size(calc-size(min-content, size + 20px), 2 * size)",
        "0px",
        0.25,
        CssMathInterpOptions{},
    )?;
    expect(r_nested_rev.discrete).toBe(false);
    expect(r_nested_rev.serialized.asSlice()).toEqual("calc-size(calc-size(min-content, 20px + size), 0px + (1.5 * size))");

    // 两侧均为嵌套 calc-size 且内层 basis 结构等价 -> 保留嵌套结构仅插值外层表达式
    const r_nested_both = interpolateCalcSize(
        alloc,
        "calc-size(calc-size(min-content, size + 20px), size)",
        "calc-size(calc-size(min-content, 20px + size), 3 * size)",
        0.5,
        CssMathInterpOptions{},
    )?;
    expect(r_nested_both.discrete).toBe(false);
    expect(r_nested_both.expr.nestingDepth()).toBe(2);
    expect(r_nested_both.serialized.asSlice()).toEqual("calc-size(calc-size(min-content, 20px + size), 2 * size)");
    expect(approxEq(r_nested_both.expr.evalPx(CssMathEvalContext{ basis_px: 100.0 })?, 240.0, 1e-6)).toBe(true);

    // 3 层嵌套与 0px 插值：保留完整 2 层内嵌 basis
    const r_nested3 = interpolateCalcSize(
        alloc,
        "0px",
        "calc-size(calc-size(calc-size(auto, size + 10px), 2 * size), 3 * size)",
        0.5,
        CssMathInterpOptions{},
    )?;
    expect(r_nested3.discrete).toBe(false);
    expect(r_nested3.expr.nestingDepth()).toBe(3);
    expect(r_nested3.serialized.asSlice()).toEqual("calc-size(calc-size(calc-size(auto, 10px + size), 2 * size), 0px + (1.5 * size))");
    expect(approxEq(r_nested3.expr.evalPx(CssMathEvalContext{ basis_px: 50.0 })?, 180.0, 1e-6)).toBe(true);

    // 3. `interpolate-size: allow-keywords`：裸 auto <-> 0px、fit-content <-> 100px
    const kw_opts = CssMathInterpOptions{ allow_keywords: true };
    const r_kw1 = interpolateCalcSize(alloc, "auto", "0px", 0.25, kw_opts)?;
    expect(r_kw1.discrete).toBe(false);
    expect(r_kw1.serialized.asSlice()).toEqual("calc-size(auto, 0px + (0.75 * size))");
    expect(approxEq(r_kw1.expr.evalPx(CssMathEvalContext{ basis_px: 200.0 })?, 150.0, 1e-6)).toBe(true);

    const r_kw2 = interpolateCalcSize(alloc, "fit-content", "100px", 0.5, kw_opts)?;
    expect(r_kw2.discrete).toBe(false);
    expect(r_kw2.serialized.asSlice()).toEqual("calc-size(fit-content, 50px + (0.5 * size))");
    expect(approxEq(r_kw2.expr.evalPx(CssMathEvalContext{ basis_px: 200.0 })?, 150.0, 1e-6)).toBe(true);

    // 4. WPT calc-size-interpolation-expansion.html 全量 11 条 subtest 精确字符串断言
    // subtest 3 (task-capsurf-20261226-css-math-nested-nodistrib): 非分配乘积 `(1.5 * (20px + size))`
    const r_exp_s3 = interpolateCalcSize(
        alloc,
        "calc-size(min-content, size * 4)",
        "calc-size(calc-size(min-content, size + 20px), 2 * size)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp_s3.discrete).toBe(false);
    expect(r_exp_s3.serialized.asSlice()).toEqual("calc-size(min-content, size + (1.5 * (20px + size)))");
    expect(approxEq(r_exp_s3.expr.evalPx(CssMathEvalContext{ basis_px: 100.0 })?, 280.0, 1e-6)).toBe(true);

    // subtest 4: start: calc-size(fit-content, 20px), end: calc-size(calc-size(fit-content, 40px), size), p=0.75 -> calc-size(fit-content, 35px)
    const r_exp2 = interpolateCalcSize(
        alloc,
        "calc-size(fit-content, 20px)",
        "calc-size(calc-size(fit-content, 40px), size)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp2.discrete).toBe(false);
    expect(r_exp2.serialized.asSlice()).toEqual("calc-size(fit-content, 35px)");

    // subtest 5: start: calc-size(any, 20px), end: calc-size(calc-size(fit-content, 40px), size), p=0.75 -> calc-size(fit-content, 35px)
    const r_exp_s5 = interpolateCalcSize(
        alloc,
        "calc-size(any, 20px)",
        "calc-size(calc-size(fit-content, 40px), size)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp_s5.discrete).toBe(false);
    expect(r_exp_s5.serialized.asSlice()).toEqual("calc-size(fit-content, 35px)");

    // subtest 6: start: calc-size(calc-size(any, 30px), 20px), end: calc-size(calc-size(fit-content, 40px), size), p=0.75 -> calc-size(fit-content, 35px)
    const r_exp_s6 = interpolateCalcSize(
        alloc,
        "calc-size(calc-size(any, 30px), 20px)",
        "calc-size(calc-size(fit-content, 40px), size)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp_s6.discrete).toBe(false);
    expect(r_exp_s6.serialized.asSlice()).toEqual("calc-size(fit-content, 35px)");

    // subtest 7: 嵌套 min() 与多重非分配乘积精确字符串对齐 WPT line 73
    const r_exp_s7 = interpolateCalcSize(
        alloc,
        "calc-size(fit-content, 20px)",
        "calc-size(calc-size(fit-content, 3 * size + 10px), min(size + 20px, 2 * size - 30px) + ((2 * size) + 80px))",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp_s7.discrete).toBe(false);
    expect(r_exp_s7.serialized.asSlice()).toEqual(
        "calc-size(fit-content, 5px + (0.75 * (80px + min(30px + (3 * size), -30px + (2 * (10px + (3 * size)))) + (2 * (10px + (3 * size))))))",
    );
    expect(approxEq(r_exp_s7.expr.evalPx(CssMathEvalContext{ basis_px: 100.0 })?, 777.5, 1e-6)).toBe(true);

    // subtest 8 (task-capsurf-20261226-css-math-nested-nodistrib 用例 2):
    // calc-size(50%, size) <-> calc-size(calc-size(45%, (2 * size)), size + 20px) at p=0.75
    const r_exp_s8 = interpolateCalcSize(
        alloc,
        "calc-size(50%, size)",
        "calc-size(calc-size(45%, (2 * size)), size + 20px)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp_s8.discrete).toBe(false);
    expect(r_exp_s8.serialized.asSlice()).toEqual("calc-size(100%, (0.125 * size) + (0.75 * (20px + (0.9 * size))))");
    expect(approxEq(r_exp_s8.expr.evalPx(CssMathEvalContext{ percent_base_px: 200.0 })?, 175.0, 1e-6)).toBe(true);

    // start: calc-size(40%, size), end: calc-size(calc-size(10px, (2 * size)), size + 20px), p=0.75
    // -> calc-size(100%, 30px + (0.1 * size))
    const r_exp3 = interpolateCalcSize(
        alloc,
        "calc-size(40%, size)",
        "calc-size(calc-size(10px, (2 * size)), size + 20px)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp3.discrete).toBe(false);
    expect(r_exp3.serialized.asSlice()).toEqual("calc-size(100%, 30px + (0.1 * size))");

    // start: calc-size(80px, size), end: calc-size(calc-size(10px, (2 * size)), size + 20px), p=0.75
    // -> calc-size(any, 50px)
    const r_exp4 = interpolateCalcSize(
        alloc,
        "calc-size(80px, size)",
        "calc-size(calc-size(10px, (2 * size)), size + 20px)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp4.discrete).toBe(false);
    expect(r_exp4.serialized.asSlice()).toEqual("calc-size(any, 50px)");

    // start: calc-size(80px, size), end: calc-size(calc-size(any, 20px), size + 20px), p=0.75
    // -> calc-size(any, 50px)
    const r_exp5 = interpolateCalcSize(
        alloc,
        "calc-size(80px, size)",
        "calc-size(calc-size(any, 20px), size + 20px)",
        0.75,
        CssMathInterpOptions{},
    )?;
    expect(r_exp5.discrete).toBe(false);
    expect(r_exp5.serialized.asSlice()).toEqual("calc-size(any, 50px)");

    // 5. WPT calc-size-height-interpolation.html: 长度/百分比/calc-size 组合
    // calc-size(50px, size) <-> calc-size(min-content, size) 可插值（50px 归约为 any）
    const r_len_kw = interpolateCalcSize(
        alloc,
        "calc-size(50px, size)",
        "calc-size(min-content, size)",
        0.5,
        CssMathInterpOptions{},
    )?;
    expect(r_len_kw.discrete).toBe(false);
    expect(approxEq(r_len_kw.expr.evalPx(CssMathEvalContext{ basis_px: 100.0 })?, 75.0, 1e-6)).toBe(true);

    // calc-size(auto, size) <-> 50% 可插值（裸 50% 归约为 calc-size(any, 50%)）
    const r_auto_pct = interpolateCalcSize(alloc, "calc-size(auto, size)", "50%", 0.75, CssMathInterpOptions{})?;
    expect(r_auto_pct.discrete).toBe(false);
    expect(approxEq(r_auto_pct.expr.evalPx(CssMathEvalContext{ basis_px: 100.0, percent_base_px: 300.0 })?, 137.5, 1e-6)).toBe(true);

    // 6. 不可插值场景（discrete: true）
    const d1 = interpolateCalcSize(alloc, "calc-size(auto, size)", "calc-size(min-content, size)", 0.25, CssMathInterpOptions{})?;
    expect(d1.discrete).toBe(true);
    expect(d1.serialized.asSlice()).toEqual("calc-size(auto, size)");

    const d2 = interpolateCalcSize(alloc, "calc-size(auto, size)", "calc-size(min-content, size)", 0.75, CssMathInterpOptions{})?;
    expect(d2.discrete).toBe(true);
    expect(d2.serialized.asSlice()).toEqual("calc-size(min-content, size)");

    expect(canInterpolateCalcSize(alloc, "auto", "fit-content", true)).toBe(false);
    expect(canInterpolateCalcSize(alloc, "stretch", "auto", true)).toBe(false);
    expect(canInterpolateCalcSize(alloc, "calc-size(auto, size)", "calc-size(50%, size)", false)).toBe(false);
    expect(canInterpolateCalcSize(alloc, "calc-size(50%, size)", "calc-size(min-content, size)", false)).toBe(false);
    // numeric-only 模式下裸 auto 不能与 calc-size(50px, size) 插值
    expect(canInterpolateCalcSize(alloc, "auto", "calc-size(50px, size)", false)).toBe(false);

    // 7. WPT #10369: 20 层嵌套 calc-size() 可原生解析求值（上限 32），但 2^20 指数展开在插值时触发离散回退保护
    const deep20 = "calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(calc-size(auto, size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2), size / 2 + size / 2)";
    const deep20_px = evaluateCalcSizePx(alloc, deep20, 100.0, 200.0)?;
    expect(approxEq(deep20_px, 100.0, 1e-6)).toBe(true);
    const d_deep = interpolateCalcSize(alloc, deep20, "calc-size(auto, size * 3)", 0.5, CssMathInterpOptions{})?;
    expect(d_deep.discrete).toBe(true);
});

test("cssMathTypedAst: evaluateCalcSizePx and zero-leak allocator verification", () => {
    const alloc = std.testing.allocator;

    // WPT: calc-size(37px, size * 2 + 7% + 12px) with percent_base = 200 -> 74 + 14 + 12 = 100px
    expect(approxEq(evaluateCalcSizePx(alloc, "calc-size(37px, size * 2 + 7% + 12px)", 0.0, 200.0)?, 100.0, 1e-6)).toBe(true);

    // 嵌套求值：calc-size(calc-size(100px, size * 2), size * 2) = 400px
    expect(approxEq(evaluateCalcSizePx(alloc, "calc-size(calc-size(100px, size * 2), size * 2)", 0.0, 200.0)?, 400.0, 1e-6)).toBe(true);

    // 非线性函数嵌套求值：calc-size(auto, min(size + 20px, 2 * size - 30px))
    expect(approxEq(evaluateCalcSizePx(alloc, "calc-size(auto, min(size + 20px, 2 * size - 30px))", 100.0, 200.0)?, 120.0, 1e-6)).toBe(true);
    expect(approxEq(evaluateCalcSizePx(alloc, "calc-size(auto, min(size + 20px, 2 * size - 30px))", 30.0, 200.0)?, 30.0, 1e-6)).toBe(true);

    // 相对单位完整上下文求值
    const ctx = CssMathEvalContext{
        basis_px: 120.0,
        percent_base_px: 400.0,
        font_size_px: 16.0,
        root_font_size_px: 20.0,
        viewport_width_px: 1000.0,
        viewport_height_px: 800.0,
    };
    // 0.5 * 120 (60) + 10% of 400 (40) + 2em (32) + 1rem (20) + 5vw (50) = 202px
    expect(approxEq(evaluateCalcSizePxWithContext(alloc, "calc-size(auto, 0.5 * size + 10% + 2em + 1rem + 5vw)", ctx)?, 202.0, 1e-6)).toBe(true);
});

test("cssMathTypedAst: WPT infinity interpolation, nested min() calc-size & DebugAllocator 0-byte leak audit", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    {
        // WPT calc-interpolation.html: 0px <-> calc(infinity * 1px)
        const inf0 = interpolateCalcString(alloc, "0px", "calc(infinity * 1px)", 0.0)?;
        expect(inf0.asSlice()).toEqual("0px");
        const inf_pos = interpolateCalcString(alloc, "0px", "calc(infinity * 1px)", 0.5)?;
        expect(inf_pos.asSlice()).toEqual("calc(infinity * 1px)");
        const inf_neg = interpolateCalcString(alloc, "0px", "calc(infinity * 1px)", -0.25)?;
        expect(inf_neg.asSlice()).toEqual("calc(-infinity * 1px)");

        // 连续双负号与正负混写
        const s_sub = simplifyCssMathString(alloc, "calc(10px - -5px + -3px)")?;
        expect(s_sub.asSlice()).toEqual("12px");

        // extractLinearTerms / scale / substituteSize / flatten 方法直调覆盖
        const lin_ast = parseCssMathAst(alloc, "calc(50% + 20px + 2em)")?;
        expect(lin_ast.isPureLinear()).toBe(true);
        const terms = lin_ast.extractLinearTerms(alloc)?;
        expect(terms.len).toBe(3);
        expect(terms.items[0].unit == .Percent && approxEq(terms.items[0].value, 50.0, 1e-6)).toBe(true);
        expect(terms.items[1].unit == .Em && approxEq(terms.items[1].value, 2.0, 1e-6)).toBe(true);
        expect(terms.items[2].unit == .Px && approxEq(terms.items[2].value, 20.0, 1e-6)).toBe(true);

        const scaled = lin_ast.scale(alloc, 0.5, false)?;
        const scaled_s = scaled.serialize(alloc)?;
        expect(scaled_s.asSlice()).toEqual("calc(25% + 1em + 10px)");

        const size_expr = CssMathAst.parseWithOptions(alloc, "2 * size + 10px", CssMathParseOptions{ allow_size_keyword: true })?;
        expect(size_expr.containsSizeKeyword()).toBe(true);
        const rep = parseCssMathAst(alloc, "50% - 5px")?;
        const sub = size_expr.substituteSize(alloc, &rep)?;
        const sub_s = sub.serialize(alloc)?;
        expect(sub_s.asSlice()).toEqual("100%");

        // WPT calc-size-interpolation-expansion.html #7: 嵌套 min() 表达式插值与像素求值
        const complex_end = "calc-size(calc-size(fit-content, 3 * size + 10px), min(size + 20px, 2 * size - 30px) + ((2 * size) + 80px))";
        const r_complex = interpolateCalcSize(alloc, "calc-size(fit-content, 20px)", complex_end, 0.75, CssMathInterpOptions{})?;
        expect(r_complex.discrete).toBe(false);
        expect(approxEq(r_complex.expr.evalPx(CssMathEvalContext{ basis_px: 100.0 })?, 777.5, 1e-6)).toBe(true);
        expect(approxEq(r_complex.expr.evalPx(CssMathEvalContext{ basis_px: 10.0 })?, 162.5, 1e-6)).toBe(true);

        // 嵌套 calc-size 保留插值路径（路径 A & 路径 B）零泄漏审计
        const r_keep_a = interpolateCalcSize(
            alloc,
            "0px",
            "calc-size(calc-size(min-content, size + 20px), 2 * size)",
            0.75,
            CssMathInterpOptions{},
        )?;
        expect(r_keep_a.serialized.asSlice()).toEqual("calc-size(calc-size(min-content, 20px + size), 0px + (1.5 * size))");
        const r_keep_b = interpolateCalcSize(
            alloc,
            "calc-size(calc-size(min-content, size + 20px), size)",
            "calc-size(calc-size(min-content, 20px + size), 3 * size)",
            0.5,
            CssMathInterpOptions{},
        )?;
        expect(r_keep_b.serialized.asSlice()).toEqual("calc-size(calc-size(min-content, 20px + size), 2 * size)");

        // CssCalcSizeExpr.flatten 方法覆盖
        const nested_cs = parseCalcSize(alloc, "calc-size(calc-size(fit-content, size + 10px), 3 * size)")?;
        const flat_cs = nested_cs.flatten(alloc)?;
        const flat_s = flat_cs.serialize(alloc)?;
        expect(flat_s.asSlice()).toEqual("calc-size(fit-content, 30px + (3 * size))");

        // 错误路径与离散回退路径也必须零泄漏
        expectError(parseCssMathAst(alloc, "calc(10px + 5deg)"), CssMathAstError.IncompatibleDimensions);
        expectError(parseCssMathAst(alloc, "calc(10px / 0)"), CssMathAstError.DivisionByZero);
        expectError(parseCalcSize(alloc, "calc-size(any, size)"), CssMathAstError.SizeKeywordNotAllowed);
        const d_res = interpolateCalcSize(alloc, "auto", "min-content", 0.5, CssMathInterpOptions{ allow_keywords: true })?;
        expect(d_res.discrete).toBe(true);
        const c_disc = interpolateCalcStringWithOptions(alloc, "10px", "2s", 0.25, CssMathInterpOptions{})?;
        expect(c_disc.discrete).toBe(true);
    }

    // 严格 0 字节泄漏验证！
    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
