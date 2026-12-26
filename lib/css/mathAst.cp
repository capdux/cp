// lib/css/mathAst.cp
// Unified Public Entry for cap:css Typed Math AST & CSS Values 5 `calc-size(<basis>, <expr>)` Nested AST / Interpolation Engine.
// Pure Safe CP Strict-RAII (`OwnedBytes` / `ManagedVec`), 0 raw allocations, 0 leaks.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

export * from "./mathUnits.cp";
export * from "./mathAstCore.cp";

import {
    CSS_MATH_AST_MAX_DEPTH,
    CSS_MATH_AST_MAX_CALC_SIZE_DEPTH,
    CSS_MATH_AST_MAX_NODES,
    CSS_MATH_AST_EPS,
    CssMathAstError,
    CssMathDimension,
    CssMathUnit,
    CssMathNodeKind,
    CssMathNode,
    CssMathEvalContext,
    CssMathParseOptions,
    CssMathSerializeOptions,
    CssMathInterpOptions,
    cssMathAstEqlCI,
    cssMathAstStartsWithCI,
    cssMathAstTrimWs,
    cssMathAstCleanFloat,
} from "./mathUnits.cp";

import {
    CssMathAst,
    cssMathCloneNodeInto,
    cssMathScaleNodeInPlace,
    cssMathScaleNodeWithMode,
    cssMathSimplifyNodeInto,
    cssMathSimplifyNodeWithMode,
    cssMathSubstituteSizeInto,
    cssMathSubstituteSizeWithMode,
    cssMathEvalNodeWithCtx,
    cssMathSerializeRootNode,
} from "./mathAstCore.cp";

// ============================================================================
// 9. `calc-size(<basis>, <expr>)` Nested AST, Flattening & Interpolation
// ============================================================================

/// CSS Values 5 `<calc-size-basis>` 类别
pub enum CssCalcSizeBasisKind: u8 {
    Any = 0,
    Auto = 1,
    MinContent = 2,
    MaxContent = 3,
    FitContent = 4,
    Stretch = 5,
    Contain = 6,
    Content = 7,
    LengthExpr = 8,

    /// 解析 CSS 内在尺寸 / `any` 关键字
    pub static fn parseKeyword(raw: []const u8): CssCalcSizeBasisKind? {
        const s = cssMathAstTrimWs(raw);
        if (cssMathAstEqlCI(s, "any")) return .Any;
        if (cssMathAstEqlCI(s, "auto")) return .Auto;
        if (cssMathAstEqlCI(s, "min-content")) return .MinContent;
        if (cssMathAstEqlCI(s, "max-content")) return .MaxContent;
        if (cssMathAstEqlCI(s, "fit-content")) return .FitContent;
        if (cssMathAstEqlCI(s, "stretch")) return .Stretch;
        if (cssMathAstEqlCI(s, "contain")) return .Contain;
        if (cssMathAstEqlCI(s, "content")) return .Content;
        return null;
    }

    /// 返回规范小写关键字字符串（`LengthExpr` 返回 `""`）
    pub fn asKeywordStr(): []const u8 {
        return switch (_) {
            .Any => "any",
            .Auto => "auto",
            .MinContent => "min-content",
            .MaxContent => "max-content",
            .FitContent => "fit-content",
            .Stretch => "stretch",
            .Contain => "contain",
            .Content => "content",
            .LengthExpr => "",
        };
    }

    /// 是否为具体内在尺寸关键字（非 `any`、非 `LengthExpr`）
    pub fn isIntrinsicKeyword(): bool {
        return switch (_) {
            .Auto, .MinContent, .MaxContent, .FitContent, .Stretch, .Contain, .Content => true,
            else => false,
        };
    }
}

/// 嵌套 `calc-size(<basis>, <expr>)` AST（单 Arena 无裸指针 Strict-RAII）
///
/// 任意 `k` 层嵌套 `calc-size(calc-size(B, E1), E2)` 线性存储为：
/// - `base_kind` + `base_root`（最内层 basis `B`）
/// - `layer_roots[0 .. k]`（从最内层 `E1` 到最外层 `Ek`）
pub struct CssCalcSizeExpr {
    pub alloc: std.mem.Allocator,
    pub arena: CssMathAst,
    pub base_kind: CssCalcSizeBasisKind = .Any,
    pub base_root: u32? = null,
    pub layer_roots: ManagedVec<u32>,
    /// W3C CSSWG #10369: 估算未化简前的 `size` 关键字展开倍增因子（拦截 `2^20` 级插值展开爆炸）
    pub raw_size_expansion: usize = 1,

    pub static fn init(alloc: std.mem.Allocator): CssCalcSizeExpr {
        return CssCalcSizeExpr{
            alloc: alloc,
            arena: CssMathAst.init(alloc),
            base_kind: .Any,
            base_root: null,
            layer_roots: ManagedVec<u32>.init(alloc),
            raw_size_expansion: 1,
        };
    }

    ~init() {
        _.arena.deinit();
        _.layer_roots.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// 返回嵌套层数（单层 `calc-size(B, E)` 为 1，双层嵌套为 2）
    pub fn nestingDepth(): usize {
        return _.layer_roots.len;
    }

    /// 返回最外层表达式节点索引
    pub fn outerExprRoot(): u32? {
        if (_.layer_roots.len == 0) return null;
        return _.layer_roots.items[_.layer_roots.len - 1];
    }

    /// 将当前嵌套 `calc-size` 展平为单层（`calc-size(calc-size(B, E1), E2) -> calc-size(B, E2[size := E1])`）
    pub fn flatten(alloc: std.mem.Allocator): CssCalcSizeExpr ! CssMathAstError {
        const res = flattenCalcSize(alloc, &_)?;
        return res;
    }

    /// 在给定上下文下求值出最终像素值 `f64`
    pub fn evalPx(&_, ctx: CssMathEvalContext): f64 ! CssMathAstError {
        if (_.layer_roots.len == 0) return err.EmptyExpression;
        let cur_basis: f64 = ctx.basis_px;
        if (_.base_kind == .LengthExpr) {
            const br = _.base_root ?? return err.InvalidCalcSizeBasis;
            cur_basis = cssMathEvalNodeWithCtx(&_.arena, br, ctx)?;
        }
        for (layer_root of _.layer_roots.asSlice()) {
            const lctx = CssMathEvalContext{
                basis_px: cur_basis,
                percent_base_px: ctx.percent_base_px,
                font_size_px: ctx.font_size_px,
                root_font_size_px: ctx.root_font_size_px,
                viewport_width_px: ctx.viewport_width_px,
                viewport_height_px: ctx.viewport_height_px,
                container_width_px: ctx.container_width_px,
                container_height_px: ctx.container_height_px,
                has_percent_base: ctx.has_percent_base,
            };
            cur_basis = cssMathEvalNodeWithCtx(&_.arena, layer_root, lctx)?;
        }
        return cur_basis;
    }

    /// 序列化为规范 `calc-size(...)` 字符串
    pub fn serialize(&_, alloc: std.mem.Allocator): OwnedBytes ! CssMathAstError {
        return _.serializeWithOptions(alloc, CssMathSerializeOptions{ wrap_calc: false });
    }

    /// 按自定义选项序列化 `calc-size(...)`
    pub fn serializeWithOptions(
        &_,
        alloc: std.mem.Allocator,
        opts: CssMathSerializeOptions,
    ): OwnedBytes ! CssMathAstError {
        let out = OwnedBytes.init(alloc);
        if (_.layer_roots.len == 0) return out;
        const inner_opts = CssMathSerializeOptions{
            wrap_calc: false,
            preserve_zero_terms: opts.preserve_zero_terms,
            paren_frac_size: opts.paren_frac_size,
        };
        serializeCalcSizeLayers(&out, _, _.layer_roots.len - 1, inner_opts)?;
        return out;
    }
}

fn serializeCalcSizeLayers(
    out: *OwnedBytes,
    cs: &CssCalcSizeExpr,
    layer_idx: usize,
    opts: CssMathSerializeOptions,
): void ! CssMathAstError {
    out.appendSlice("calc-size(") catch return err.OutOfMemory;
    if (layer_idx == 0) {
        if (cs.base_kind == .LengthExpr) {
            const br = cs.base_root ?? return err.InvalidCalcSizeBasis;
            cssMathSerializeRootNode(out, &cs.arena, br, CssMathSerializeOptions{ wrap_calc: true })?;
        } else {
            out.appendSlice(cs.base_kind.asKeywordStr()) catch return err.OutOfMemory;
        }
    } else {
        serializeCalcSizeLayers(out, cs, layer_idx - 1, opts)?;
    }
    out.appendSlice(", ") catch return err.OutOfMemory;
    cssMathSerializeRootNode(out, &cs.arena, cs.layer_roots.items[layer_idx], opts)?;
    out.appendByte(')') catch return err.OutOfMemory;
}

/// 切分 `calc-size(...)` 外壳并找到顶层逗号位置（返回 `inner`, `comma_pos?`, `comma_count`）
struct CalcSizeSplit {
    inner: []const u8,
    comma_pos: usize?,
    comma_count: usize,
}

fn splitCalcSizeArgs(raw: []const u8): CalcSizeSplit? {
    const s = cssMathAstTrimWs(raw);
    if (s.len < 11 || !cssMathAstStartsWithCI(s, "calc-size(") || s[s.len - 1] != ')') {
        return null;
    }
    // 校验最外层括号严格在末尾闭合
    let depth: i32 = 0;
    for (i of 9..s.len) {
        if (s[i] == '(') {
            depth += 1;
        } else if (s[i] == ')') {
            depth -= 1;
            if (depth == 0 && i + 1 < s.len) return null;
            if (depth < 0) return null;
        }
    }
    if (depth != 0) return null;

    const inner = cssMathAstTrimWs(s[10 .. s.len - 1]);
    if (inner.len == 0) return null;

    let pd: i32 = 0;
    let first_comma: usize? = null;
    let count: usize = 0;
    for (i of 0..inner.len) {
        const c = inner[i];
        if (c == '(') {
            pd += 1;
        } else if (c == ')' && pd > 0) {
            pd -= 1;
        } else if (c == ',' && pd == 0) {
            if (first_comma == null) first_comma = i;
            count += 1;
        }
    }
    return CalcSizeSplit{
        inner: inner,
        comma_pos: first_comma,
        comma_count: count,
    };
}

fn isCssIdentChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

fn countRawSizeTokens(expr_raw: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i + 4 <= expr_raw.len) {
        const b0 = expr_raw[i] | 0x20;
        const b1 = expr_raw[i + 1] | 0x20;
        const b2 = expr_raw[i + 2] | 0x20;
        const b3 = expr_raw[i + 3] | 0x20;
        if (b0 == 's' && b1 == 'i' && b2 == 'z' && b3 == 'e') {
            const left_ok = i == 0 || !isCssIdentChar(expr_raw[i - 1]);
            const right_ok = (i + 4 == expr_raw.len) || !isCssIdentChar(expr_raw[i + 4]);
            if (left_ok && right_ok) {
                count += 1;
                i += 4;
                continue;
            }
        }
        i += 1;
    }
    return count;
}

fn parseCalcSizeInto(
    cs: *CssCalcSizeExpr,
    raw: []const u8,
    allow_one_arg: bool,
    font_size_px: f64?,
    depth: usize,
): void ! CssMathAstError {
    if (depth >= CSS_MATH_AST_MAX_CALC_SIZE_DEPTH) {
        return err.MaxDepthExceeded;
    }
    const split = splitCalcSizeArgs(raw) ?? return err.UnexpectedToken;
    if (split.comma_count > 1) return err.InvalidArity;

    let basis_raw: []const u8 = "";
    let expr_raw: []const u8 = "";
    let is_one_arg = false;

    if (ci := split.comma_pos) {
        basis_raw = cssMathAstTrimWs(split.inner[0..ci]);
        expr_raw = cssMathAstTrimWs(split.inner[(ci + 1)..]);
        if (basis_raw.len == 0 || expr_raw.len == 0) return err.InvalidArity;
    } else {
        if (!allow_one_arg) return err.InvalidArity;
        basis_raw = split.inner;
        expr_raw = "size";
        is_one_arg = true;
    }

    let basis_is_literal_any = false;
    if (cssMathAstStartsWithCI(basis_raw, "calc-size(")) {
        parseCalcSizeInto(cs, basis_raw, allow_one_arg, font_size_px, depth + 1)?;
    } else if (kw := CssCalcSizeBasisKind.parseKeyword(basis_raw)) {
        if (kw == .Any) {
            if (is_one_arg) return err.InvalidCalcSizeBasis;
            basis_is_literal_any = true;
        }
        cs.base_kind = kw;
        cs.base_root = null;
    } else {
        const b_ast = CssMathAst.parseWithOptions(cs.alloc, basis_raw, CssMathParseOptions{
            allow_size_keyword: false,
            resolve_em_px: font_size_px,
        })?;
        if (!b_ast.rootDimension().isLengthLike()) {
            return err.InvalidCalcSizeBasis;
        }
        cs.base_kind = .LengthExpr;
        cs.base_root = cssMathCloneNodeInto(&cs.arena, &b_ast, b_ast.root)?;
    }

    const raw_refs = countRawSizeTokens(expr_raw);
    if (raw_refs > 1) {
        if (cs.raw_size_expansion > CSS_MATH_AST_MAX_NODES / raw_refs) {
            cs.raw_size_expansion = CSS_MATH_AST_MAX_NODES + 1;
        } else {
            cs.raw_size_expansion *= raw_refs;
        }
    }

    const e_ast = CssMathAst.parseWithOptions(cs.alloc, expr_raw, CssMathParseOptions{
        allow_size_keyword: !basis_is_literal_any,
        resolve_em_px: font_size_px,
    })?;
    if (!e_ast.rootDimension().isLengthLike()) {
        return err.IncompatibleDimensions;
    }
    const e_root = cssMathCloneNodeInto(&cs.arena, &e_ast, e_ast.root)?;
    cs.layer_roots.push(e_root) catch return err.OutOfMemory;
}

/// 解析 `calc-size(<basis>)`（1 参）与 `calc-size(<basis>, <expr>)`（2 参），支持任意合法嵌套
pub fn parseCalcSize(alloc: std.mem.Allocator, raw: []const u8): CssCalcSizeExpr ! CssMathAstError {
    return parseCalcSizeStrict(alloc, raw, true);
}

/// 按严格模式解析 `calc-size(...)`（`allow_one_arg = false` 时强制要求标准 2 参格式）
pub fn parseCalcSizeStrict(
    alloc: std.mem.Allocator,
    raw: []const u8,
    allow_one_arg: bool,
): CssCalcSizeExpr ! CssMathAstError {
    let cs = CssCalcSizeExpr.init(alloc);
    parseCalcSizeInto(&cs, raw, allow_one_arg, null, 0)?;
    return cs;
}

/// 零泄漏校验 CSS `calc-size(...)` 属性值语法合法性（可直接替代 CapSurf `isValidCalcSize`）
pub fn isValidCalcSizeSyntax(
    alloc: std.mem.Allocator,
    raw: []const u8,
    prop: []const u8,
    allow_one_arg: bool,
): bool {
    const cs = parseCalcSizeStrict(alloc, raw, allow_one_arg) catch return false;
    if (cs.base_kind == .Auto && cssMathAstStartsWithCI(prop, "max-")) {
        return false;
    }
    if (cs.base_kind == .Content && !cssMathAstEqlCI(prop, "flex-basis")) {
        return false;
    }
    return true;
}

/// 规范化展平嵌套 `calc-size(calc-size(B, E1), E2)` -> `calc-size(B, E2[size := E1])`
pub fn flattenCalcSize(alloc: std.mem.Allocator, cs: &CssCalcSizeExpr): CssCalcSizeExpr ! CssMathAstError {
    if (cs.layer_roots.len == 0) return err.EmptyExpression;
    let out = CssCalcSizeExpr.init(alloc);
    out.base_kind = cs.base_kind;
    if (br := cs.base_root) {
        out.base_root = cssMathSimplifyNodeInto(&out.arena, &cs.arena, br, false)?;
    }

    let acc = cssMathSimplifyNodeInto(&out.arena, &cs.arena, cs.layer_roots.items[0], false)?;
    for (i of 1..cs.layer_roots.len) {
        let step_ast = CssMathAst.init(alloc);
        const sub = cssMathSubstituteSizeInto(&step_ast, &cs.arena, cs.layer_roots.items[i], &out.arena, acc)?;
        acc = cssMathSimplifyNodeInto(&out.arena, &step_ast, sub, false)?;
    }
    out.layer_roots.push(acc) catch return err.OutOfMemory;
    return out;
}

/// 规范化序列化 `calc-size(...)` 字符串（保留嵌套结构，折叠绝对长度/可选 `em` 解析）
pub fn normalizeCalcSizeString(
    alloc: std.mem.Allocator,
    raw: []const u8,
    font_size_px: f64?,
): OwnedBytes ! CssMathAstError {
    let cs = CssCalcSizeExpr.init(alloc);
    parseCalcSizeInto(&cs, raw, false, font_size_px, 0)?;
    return cs.serializeWithOptions(alloc, CssMathSerializeOptions{
        wrap_calc: false,
        paren_frac_size: font_size_px != null,
    });
}

/// 非分配式展平（用于 `calc-size()` 插值展开，对齐 WPT `calc-size-interpolation-expansion.html`）：
/// 将内层 `E1` 代入外层 `E2` 时，标量系数乘以非单项 `Sum` 保持 `(k * (sum))` 乘积结构不分配展开。
fn flattenCalcSizeNoDistrib(alloc: std.mem.Allocator, cs: &CssCalcSizeExpr): CssCalcSizeExpr ! CssMathAstError {
    if (cs.layer_roots.len == 0) return err.EmptyExpression;
    // W3C CSSWG #10369: 拦截未化简前的指数级 `size` 替换展开（如 20 层 `size/2 + size/2`）并触发离散回退
    if (cs.raw_size_expansion > CSS_MATH_AST_MAX_NODES) {
        return err.ExpansionLimitExceeded;
    }
    let out = CssCalcSizeExpr.init(alloc);
    out.base_kind = cs.base_kind;
    if (br := cs.base_root) {
        out.base_root = cssMathSimplifyNodeWithMode(&out.arena, &cs.arena, br, false, false)?;
    }

    let acc = cssMathSimplifyNodeWithMode(&out.arena, &cs.arena, cs.layer_roots.items[0], false, false)?;
    for (i of 1..cs.layer_roots.len) {
        let step_ast = CssMathAst.init(alloc);
        const sub = cssMathSubstituteSizeWithMode(&step_ast, &cs.arena, cs.layer_roots.items[i], &out.arena, acc, false)?;
        acc = cssMathSimplifyNodeWithMode(&out.arena, &step_ast, sub, false, false)?;
    }
    out.layer_roots.push(acc) catch return err.OutOfMemory;
    return out;
}

/// 将单层/嵌套 `calc-size()` 归约为插值规范形（非分配模式，对齐 WPT `calc-size-interpolation-expansion.html`）：
/// - 展平所有嵌套层（非单项 `Sum` 乘积保持未分配结构）
/// - 纯定长 basis（不含 `%`）直接代入 `size` 并归约 basis 为 `any`（如 `calc-size(80px, size)` -> `calc-size(any, 80px)`）
/// - 含 `%` 的 basis（如 `40%`、`calc(50% + 10px)`）归约为 basis = `100%` 并缩放 `size`（如 `calc-size(100%, 0.4 * size)`）
fn reduceCalcSizeForInterp(alloc: std.mem.Allocator, cs: &CssCalcSizeExpr): CssCalcSizeExpr ! CssMathAstError {
    const flat = flattenCalcSizeNoDistrib(alloc, cs)?;
    if (flat.base_kind != .LengthExpr) {
        return flat;
    }
    const br = flat.base_root ?? return err.InvalidCalcSizeBasis;
    const expr_r = flat.layer_roots.items[0];

    // 情况 1：basis 不含 `%`（纯长度表达式） -> 直接将 `size` 替换为 basis，结果 basis = `any`
    if (!flat.arena.subtreeContainsUnit(br, .Percent)) {
        let out = CssCalcSizeExpr.init(alloc);
        out.base_kind = .Any;
        out.base_root = null;
        let tmp = CssMathAst.init(alloc);
        const sub = cssMathSubstituteSizeWithMode(&tmp, &flat.arena, expr_r, &flat.arena, br, false)?;
        const simp = cssMathSimplifyNodeWithMode(&out.arena, &tmp, sub, false, false)?;
        out.layer_roots.push(simp) catch return err.OutOfMemory;
        return out;
    }

    // 情况 2：basis 含 `%` -> 将 basis 中 `k%` 替换为 `(k/100) * size`，结果 basis = `100%`
    let rep_ast = CssMathAst.init(alloc);
    const rep_root = replacePercentWithSize(&rep_ast, &flat.arena, br)?;
    rep_ast.root = cssMathSimplifyNodeWithMode(&rep_ast, &rep_ast, rep_root, false, false)?;

    let out = CssCalcSizeExpr.init(alloc);
    out.base_kind = .LengthExpr;
    out.base_root = out.arena.addTerm(100.0, .Percent)?;
    let tmp = CssMathAst.init(alloc);
    const sub = cssMathSubstituteSizeWithMode(&tmp, &flat.arena, expr_r, &rep_ast, rep_ast.root, false)?;
    const simp = cssMathSimplifyNodeWithMode(&out.arena, &tmp, sub, false, false)?;
    out.layer_roots.push(simp) catch return err.OutOfMemory;
    return out;
}

fn replacePercentWithSize(dst: *CssMathAst, src: &CssMathAst, idx: u32): u32 ! CssMathAstError {
    const n = src.getNode(idx);
    if (n.kind == .Term) {
        if (n.unit == .Percent) {
            return dst.addTerm(cssMathAstCleanFloat(n.value / 100.0), .Size);
        }
        return dst.addNode(n);
    }
    let new_kids = ManagedVec<u32>.init(dst.alloc);
    for (ci of 0..(n.child_len as usize)) {
        const cid = src.children.items[(n.child_start as usize) + ci];
        const rk = replacePercentWithSize(dst, src, cid)?;
        new_kids.push(rk) catch return err.OutOfMemory;
    }
    const cstart = dst.addChildren(new_kids.asSlice())?;
    return dst.addNode(CssMathNode{
        kind: n.kind,
        dim: .LengthPercentage,
        unit: n.unit,
        value: n.value,
        func_kind: n.func_kind,
        rounding: n.rounding,
        child_start: cstart,
        child_len: new_kids.len as u32,
    });
}

/// 端点解析类别（用于区分显式 `calc-size`、裸内在关键字、裸长度值）
enum InterpEndpointKind: u8 {
    ExplicitCalcSize = 0,
    BareKeyword = 1,
    BareLength = 2,
}

struct ParsedInterpEndpoint {
    kind: InterpEndpointKind,
    raw_base_kind: CssCalcSizeBasisKind,
    cs: CssCalcSizeExpr,

    ~init() {
        _.cs.deinit();
    }
}

fn parseInterpEndpoint(
    alloc: std.mem.Allocator,
    raw: []const u8,
    font_size_px: f64?,
): ParsedInterpEndpoint ! CssMathAstError {
    const s = cssMathAstTrimWs(raw);
    if (s.len == 0 || cssMathAstEqlCI(s, "none")) return err.InvalidCalcSizeBasis;

    if (cssMathAstStartsWithCI(s, "calc-size(")) {
        let cs = CssCalcSizeExpr.init(alloc);
        parseCalcSizeInto(&cs, s, true, font_size_px, 0)?;
        const raw_bk = cs.base_kind;
        return ParsedInterpEndpoint{
            kind: .ExplicitCalcSize,
            raw_base_kind: raw_bk,
            cs: cs,
        };
    }

    if (kw := CssCalcSizeBasisKind.parseKeyword(s)) {
        if (kw == .Any) return err.InvalidCalcSizeBasis;
        let cs = CssCalcSizeExpr.init(alloc);
        cs.base_kind = kw;
        const size_node = cs.arena.addTerm(1.0, .Size)?;
        cs.layer_roots.push(size_node) catch return err.OutOfMemory;
        return ParsedInterpEndpoint{
            kind: .BareKeyword,
            raw_base_kind: kw,
            cs: cs,
        };
    }

    // 裸长度/百分比/calc 或独立 `0` -> 转换为 `calc-size(any, <len>)`
    const ast = CssMathAst.parseWithOptions(alloc, s, CssMathParseOptions{
        allow_size_keyword: false,
        resolve_em_px: font_size_px,
    })?;
    let cs = CssCalcSizeExpr.init(alloc);
    cs.base_kind = .Any;
    if (ast.rootDimension() == .Number) {
        const st = ast.getSingleTerm() ?? return err.IncompatibleDimensions;
        if (st.unit != .Number || @abs(st.value) >= CSS_MATH_AST_EPS) {
            return err.IncompatibleDimensions;
        }
        const z = cs.arena.addTerm(0.0, .Px)?;
        cs.layer_roots.push(z) catch return err.OutOfMemory;
    } else if (ast.rootDimension().isLengthLike()) {
        const r = cssMathCloneNodeInto(&cs.arena, &ast, ast.root)?;
        cs.layer_roots.push(r) catch return err.OutOfMemory;
    } else {
        return err.IncompatibleDimensions;
    }

    return ParsedInterpEndpoint{
        kind: .BareLength,
        raw_base_kind: .Any,
        cs: cs,
    };
}

/// `calc-size()` 插值结果（含离散回退标志、归约插值 AST 与规范序列化字符串）
pub struct CssCalcSizeInterpResult {
    pub discrete: bool,
    pub expr: CssCalcSizeExpr,
    pub serialized: OwnedBytes,

    ~init() {
        _.expr.deinit();
        _.serialized.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

fn makeDiscreteCalcSizeResult(
    alloc: std.mem.Allocator,
    from_raw: []const u8,
    to_raw: []const u8,
    p: f64,
): CssCalcSizeInterpResult ! CssMathAstError {
    const chosen = if (p < 0.5) cssMathAstTrimWs(from_raw) else cssMathAstTrimWs(to_raw);
    const ser = OwnedBytes.fromSlice(alloc, chosen) catch return err.OutOfMemory;
    return CssCalcSizeInterpResult{
        discrete: true,
        expr: CssCalcSizeExpr.init(alloc),
        serialized: ser,
    };
}

fn basesCompatible(a: &CssCalcSizeExpr, b: &CssCalcSizeExpr): bool {
    if (a.base_kind == .Any || b.base_kind == .Any) return true;
    if (a.base_kind == b.base_kind) return true;
    return false;
}

/// 判断嵌套 `calc-size(inner_cs, E_outer)` 是否应保留其完整内层 `calc-size` basis（不提前展平）：
/// - 要求至少 2 层嵌套，最内层 basis 为具体内在尺寸关键字（非 `any`、非定长/百分比）；
/// - 且每个内层表达式 `layer_roots[0 .. N - 1]` 均引用 `size`（若内层为常量如 `calc-size(fit-content, 40px)`，则按 WPT subtest 5 展开合并）。
fn hasPreservableNestedBasis(cs: &CssCalcSizeExpr): bool {
    if (cs.layer_roots.len < 2) return false;
    if (!cs.base_kind.isIntrinsicKeyword()) return false;
    for (i of 0..(cs.layer_roots.len - 1)) {
        if (!cs.arena.subtreeContainsUnit(cs.layer_roots.items[i], .Size)) {
            return false;
        }
    }
    return true;
}

/// 判断是否为单层 `any` 端点（含普通长度/百分比 `0px` 与单层 `calc-size(any, E)`）
fn isSingleLayerAny(cs: &CssCalcSizeExpr): bool {
    return cs.layer_roots.len == 1 && cs.base_kind == .Any;
}

/// 判断两个嵌套 `calc-size` 的内层 basis 链 `layer_roots[0 .. N - 1]` 是否规范等价
fn innerBasesStructurallyEqual(
    alloc: std.mem.Allocator,
    a: &CssCalcSizeExpr,
    b: &CssCalcSizeExpr,
): bool ! CssMathAstError {
    if (a.layer_roots.len < 2 || a.layer_roots.len != b.layer_roots.len) return false;
    if (a.base_kind != b.base_kind) return false;
    const ser_opts = CssMathSerializeOptions{ wrap_calc: false };
    if (a.base_kind == .LengthExpr) {
        const abr = a.base_root ?? return false;
        const bbr = b.base_root ?? return false;
        let sa = OwnedBytes.init(alloc);
        let sb = OwnedBytes.init(alloc);
        cssMathSerializeRootNode(&sa, &a.arena, abr, ser_opts)?;
        cssMathSerializeRootNode(&sb, &b.arena, bbr, ser_opts)?;
        if (!std.mem.eql(u8, sa.asSlice(), sb.asSlice())) return false;
    }
    const inner_layers = a.layer_roots.len - 1;
    for (i of 0..inner_layers) {
        let sa = OwnedBytes.init(alloc);
        let sb = OwnedBytes.init(alloc);
        cssMathSerializeRootNode(&sa, &a.arena, a.layer_roots.items[i], ser_opts)?;
        cssMathSerializeRootNode(&sb, &b.arena, b.layer_roots.items[i], ser_opts)?;
        if (!std.mem.eql(u8, sa.asSlice(), sb.asSlice())) return false;
    }
    return true;
}

/// 将 `src` 的内层 basis 链（`base_kind`, `base_root`, `layer_roots[0 .. N - 1]`）规范化复制到 `dst`
fn copyNormalizedInnerBasis(dst: *CssCalcSizeExpr, src: &CssCalcSizeExpr): void ! CssMathAstError {
    dst.base_kind = src.base_kind;
    if (br := src.base_root) {
        dst.base_root = cssMathSimplifyNodeInto(&dst.arena, &src.arena, br, false)?;
    } else {
        dst.base_root = null;
    }
    if (src.layer_roots.len >= 2) {
        for (i of 0..(src.layer_roots.len - 1)) {
            const norm_layer = cssMathSimplifyNodeInto(&dst.arena, &src.arena, src.layer_roots.items[i], false)?;
            dst.layer_roots.push(norm_layer) catch return err.OutOfMemory;
        }
    }
}

/// 构造外层表达式线性插值 `(1 - p) * E_a + p * E_b` 并以非分配模式化简写入 `out_cs.layer_roots`
fn appendInterpolatedOuterExpr(
    alloc: std.mem.Allocator,
    out_cs: *CssCalcSizeExpr,
    a_arena: &CssMathAst,
    a_root: u32,
    b_arena: &CssMathAst,
    b_root: u32,
    p: f64,
    preserve_zero_terms: bool,
): void ! CssMathAstError {
    let tmp = CssMathAst.init(alloc);
    const qa = cssMathCloneNodeInto(&tmp, a_arena, a_root)?;
    const scaled_a = cssMathScaleNodeWithMode(&tmp, qa, 1.0 - p, preserve_zero_terms, false)?;
    const qb = cssMathCloneNodeInto(&tmp, b_arena, b_root)?;
    const scaled_b = cssMathScaleNodeWithMode(&tmp, qb, p, preserve_zero_terms, false)?;
    const pair: [2]u32 = [scaled_a, scaled_b];
    const cstart = tmp.addChildren(pair[0..])?;
    const sum_id = tmp.addNode(CssMathNode{
        kind: .Sum,
        dim: .LengthPercentage,
        child_start: cstart,
        child_len: 2,
    })?;
    const simp_expr = cssMathSimplifyNodeWithMode(&out_cs.arena, &tmp, sum_id, preserve_zero_terms, false)?;
    out_cs.layer_roots.push(simp_expr) catch return err.OutOfMemory;
}

/// 快速判断两个尺寸/calc-size 值是否可平滑插值（可直接替代 CapSurf `animCanInterpolateSizing`）
pub fn canInterpolateCalcSize(
    alloc: std.mem.Allocator,
    from_raw: []const u8,
    to_raw: []const u8,
    allow_keywords: bool,
): bool {
    const res = interpolateCalcSize(alloc, from_raw, to_raw, 0.5, CssMathInterpOptions{
        allow_keywords: allow_keywords,
    }) catch return false;
    return !res.discrete;
}

/// WPT `css-values/calc-size/animation/` 完整插值引擎
///
/// 支持规则：
/// 1. 相同关键词 basis（如 `auto` 与 `auto`） -> `calc-size(auto, (1 - p) * E1 + p * E2)`；
/// 2. 一侧 `any`/普通长度（如 `0px`）与另一侧嵌套 `calc-size(inner_cs, E2)` -> 保留规范化后的完整嵌套 `inner_cs` 作为结果 basis，仅对外层表达式插值；
/// 3. 两侧均为嵌套 `calc-size` 且内层 basis 结构等价 -> 保留嵌套结构，仅对外层表达式插值；
/// 4. 不同非 `any` 关键词（如 `auto` vs `min-content`） -> 离散回退（`discrete: true`）；
/// 5. 其他需对齐 basis 的嵌套/定长/百分比场景 -> 规范归约为共同 basis（如 `min-content`/`100%`/`any`）并平滑插值，受最大嵌套/展开预算保护。
pub fn interpolateCalcSize(
    alloc: std.mem.Allocator,
    from_raw: []const u8,
    to_raw: []const u8,
    p: f64,
    opts: CssMathInterpOptions,
): CssCalcSizeInterpResult ! CssMathAstError {
    const ep_a = parseInterpEndpoint(alloc, from_raw, opts.font_size_px) catch {
        return makeDiscreteCalcSizeResult(alloc, from_raw, to_raw, p);
    };
    const ep_b = parseInterpEndpoint(alloc, to_raw, opts.font_size_px) catch {
        return makeDiscreteCalcSizeResult(alloc, from_raw, to_raw, p);
    };

    // CSS Values 5 `interpolate-size: numeric-only` 门控：
    // 未开启 `allow_keywords` 时，裸关键字仅允许与 `calc-size(any, ...)` 或同关键字 `calc-size(kw, ...)` 插值
    if (!opts.allow_keywords) {
        if (ep_a.kind == .BareKeyword) {
            const ok_b = ep_b.kind == .ExplicitCalcSize &&
                (ep_b.raw_base_kind == .Any || ep_b.raw_base_kind == ep_a.raw_base_kind);
            if (!ok_b) return makeDiscreteCalcSizeResult(alloc, from_raw, to_raw, p);
        }
        if (ep_b.kind == .BareKeyword) {
            const ok_a = ep_a.kind == .ExplicitCalcSize &&
                (ep_a.raw_base_kind == .Any || ep_a.raw_base_kind == ep_b.raw_base_kind);
            if (!ok_a) return makeDiscreteCalcSizeResult(alloc, from_raw, to_raw, p);
        }
    }

    // 路径 A：一侧为单层 `any`（或裸长度如 `0px`），另一侧为需保留的嵌套 `calc-size(inner_cs, E2)`
    // 按 CSS Values 5 / WPT `calc-size-interpolation-expansion.html` subtest 2：
    // 保留完整规范化后的 `inner_cs` 作为结果 basis，仅对外层表达式做 `(1 - p) * E_a + p * E_b` 插值。
    if (isSingleLayerAny(&ep_a.cs) && hasPreservableNestedBasis(&ep_b.cs)) {
        let out_cs = CssCalcSizeExpr.init(alloc);
        copyNormalizedInnerBasis(&out_cs, &ep_b.cs)?;
        appendInterpolatedOuterExpr(
            alloc,
            &out_cs,
            &ep_a.cs.arena,
            ep_a.cs.layer_roots.items[0],
            &ep_b.cs.arena,
            ep_b.cs.layer_roots.items[ep_b.cs.layer_roots.len - 1],
            p,
            opts.preserve_zero_terms,
        )?;
        const ser = out_cs.serializeWithOptions(alloc, CssMathSerializeOptions{
            wrap_calc: false,
            preserve_zero_terms: opts.preserve_zero_terms,
        })?;
        return CssCalcSizeInterpResult{
            discrete: false,
            expr: out_cs,
            serialized: ser,
        };
    }
    if (isSingleLayerAny(&ep_b.cs) && hasPreservableNestedBasis(&ep_a.cs)) {
        let out_cs = CssCalcSizeExpr.init(alloc);
        copyNormalizedInnerBasis(&out_cs, &ep_a.cs)?;
        appendInterpolatedOuterExpr(
            alloc,
            &out_cs,
            &ep_a.cs.arena,
            ep_a.cs.layer_roots.items[ep_a.cs.layer_roots.len - 1],
            &ep_b.cs.arena,
            ep_b.cs.layer_roots.items[0],
            p,
            opts.preserve_zero_terms,
        )?;
        const ser = out_cs.serializeWithOptions(alloc, CssMathSerializeOptions{
            wrap_calc: false,
            preserve_zero_terms: opts.preserve_zero_terms,
        })?;
        return CssCalcSizeInterpResult{
            discrete: false,
            expr: out_cs,
            serialized: ser,
        };
    }

    // 路径 B：两侧均为嵌套 `calc-size` 且内层 basis 结构等价 -> 保留嵌套结构，仅对外层表达式插值
    if (innerBasesStructurallyEqual(alloc, &ep_a.cs, &ep_b.cs)?) {
        let out_cs = CssCalcSizeExpr.init(alloc);
        copyNormalizedInnerBasis(&out_cs, &ep_a.cs)?;
        appendInterpolatedOuterExpr(
            alloc,
            &out_cs,
            &ep_a.cs.arena,
            ep_a.cs.layer_roots.items[ep_a.cs.layer_roots.len - 1],
            &ep_b.cs.arena,
            ep_b.cs.layer_roots.items[ep_b.cs.layer_roots.len - 1],
            p,
            opts.preserve_zero_terms,
        )?;
        const ser = out_cs.serializeWithOptions(alloc, CssMathSerializeOptions{
            wrap_calc: false,
            preserve_zero_terms: opts.preserve_zero_terms,
        })?;
        return CssCalcSizeInterpResult{
            discrete: false,
            expr: out_cs,
            serialized: ser,
        };
    }

    // 路径 C：需要对齐不同层/定长/百分比 basis 时归约到共同 basis 后插值
    const red_a = reduceCalcSizeForInterp(alloc, &ep_a.cs) catch {
        return makeDiscreteCalcSizeResult(alloc, from_raw, to_raw, p);
    };
    const red_b = reduceCalcSizeForInterp(alloc, &ep_b.cs) catch {
        return makeDiscreteCalcSizeResult(alloc, from_raw, to_raw, p);
    };

    if (!basesCompatible(&red_a, &red_b)) {
        return makeDiscreteCalcSizeResult(alloc, from_raw, to_raw, p);
    }

    let out_cs = CssCalcSizeExpr.init(alloc);
    if (red_a.base_kind != .Any) {
        out_cs.base_kind = red_a.base_kind;
        if (br := red_a.base_root) {
            out_cs.base_root = cssMathCloneNodeInto(&out_cs.arena, &red_a.arena, br)?;
        }
    } else {
        out_cs.base_kind = red_b.base_kind;
        if (br := red_b.base_root) {
            out_cs.base_root = cssMathCloneNodeInto(&out_cs.arena, &red_b.arena, br)?;
        }
    }

    appendInterpolatedOuterExpr(
        alloc,
        &out_cs,
        &red_a.arena,
        red_a.layer_roots.items[0],
        &red_b.arena,
        red_b.layer_roots.items[0],
        p,
        opts.preserve_zero_terms,
    )?;

    const ser = out_cs.serializeWithOptions(alloc, CssMathSerializeOptions{
        wrap_calc: false,
        preserve_zero_terms: opts.preserve_zero_terms,
    })?;
    return CssCalcSizeInterpResult{
        discrete: false,
        expr: out_cs,
        serialized: ser,
    };
}

/// 在给定 `basis_px` 与 `percent_base_px` 下求值 `calc-size(...)` 或常规 CSS 长度表达式为 `f64` 像素值
pub fn evaluateCalcSizePx(
    alloc: std.mem.Allocator,
    raw: []const u8,
    basis_px: f64,
    percent_base_px: f64,
): f64 ! CssMathAstError {
    return evaluateCalcSizePxWithContext(alloc, raw, CssMathEvalContext{
        basis_px: basis_px,
        percent_base_px: percent_base_px,
        has_percent_base: true,
    });
}

/// 使用完整求值上下文（字号/视口/容器/百分比基准/内在尺寸基准）求值 `calc-size(...)` 或数学表达式
pub fn evaluateCalcSizePxWithContext(
    alloc: std.mem.Allocator,
    raw: []const u8,
    ctx: CssMathEvalContext,
): f64 ! CssMathAstError {
    const s = cssMathAstTrimWs(raw);
    if (s.len == 0) return err.EmptyExpression;
    if (cssMathAstStartsWithCI(s, "calc-size(")) {
        const cs = parseCalcSize(alloc, s)?;
        return cs.evalPx(ctx);
    }
    if (kw := CssCalcSizeBasisKind.parseKeyword(s)) {
        if (kw == .Any) return err.InvalidCalcSizeBasis;
        return ctx.basis_px;
    }
    const ast = CssMathAst.parse(alloc, s)?;
    return ast.evalPx(ctx);
}
