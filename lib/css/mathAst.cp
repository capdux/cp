// lib/css/mathAst.cp
// Unified Public Entry for cap:css Typed Math AST & CSS Values 5 `calc-size(<basis>, <expr>)` Nested AST / Interpolation Engine.
// Pure Safe CP Strict-RAII (`OwnedBytes` / `ManagedVec`), 0 raw allocations, 0 leaks.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

export * from "./mathUnits.cp";
export * from "./mathAstCore.cp";

import {
    CSS_MATH_AST_MAX_CALC_SIZE_DEPTH,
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
    cssMathSimplifyNodeInto,
    cssMathSubstituteSizeInto,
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

    pub static fn init(alloc: std.mem.Allocator): CssCalcSizeExpr {
        return CssCalcSizeExpr{
            alloc: alloc,
            arena: CssMathAst.init(alloc),
            base_kind: .Any,
            base_root: null,
            layer_roots: ManagedVec<u32>.init(alloc),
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

/// 将单层/嵌套 `calc-size()` 归约为插值规范形：
/// - 展平所有嵌套层
/// - 纯定长 basis（不含 `%`）直接代入 `size` 并归约 basis 为 `any`（如 `calc-size(80px, size)` -> `calc-size(any, 80px)`）
/// - 含 `%` 的 basis（如 `40%`、`calc(50% + 10px)`）归约为 basis = `100%` 并缩放 `size`（如 `calc-size(100%, 0.4 * size)`）
fn reduceCalcSizeForInterp(alloc: std.mem.Allocator, cs: &CssCalcSizeExpr): CssCalcSizeExpr ! CssMathAstError {
    const flat = flattenCalcSize(alloc, cs)?;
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
        const sub = cssMathSubstituteSizeInto(&tmp, &flat.arena, expr_r, &flat.arena, br)?;
        const simp = cssMathSimplifyNodeInto(&out.arena, &tmp, sub, false)?;
        out.layer_roots.push(simp) catch return err.OutOfMemory;
        return out;
    }

    // 情况 2：basis 含 `%` -> 将 basis 中 `k%` 替换为 `(k/100) * size`，结果 basis = `100%`
    let rep_ast = CssMathAst.init(alloc);
    const rep_root = replacePercentWithSize(&rep_ast, &flat.arena, br)?;
    rep_ast.root = cssMathSimplifyNodeInto(&rep_ast, &rep_ast, rep_root, false)?;

    let out = CssCalcSizeExpr.init(alloc);
    out.base_kind = .LengthExpr;
    out.base_root = out.arena.addTerm(100.0, .Percent)?;
    let tmp = CssMathAst.init(alloc);
    const sub = cssMathSubstituteSizeInto(&tmp, &flat.arena, expr_r, &rep_ast, rep_ast.root)?;
    const simp = cssMathSimplifyNodeInto(&out.arena, &tmp, sub, false)?;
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
/// 2. 一侧 `any` 与另一侧具体 basis `B` -> 以 `B` 为结果 basis（支持 `auto` <-> `0px`/`calc-size(any, 0px)`）；
/// 3. 不同非 `any` 关键词（如 `auto` vs `min-content`） -> 离散回退（`discrete: true`）；
/// 4. 具体长度/百分比 basis（如 `calc-size(80px, size)` 与 `calc-size(10px, 2 * size)`） -> 归约为 `any` 或 `100%` 并平滑插值；
/// 5. 嵌套 `calc-size(calc-size(B, E1), E2)` 自动展平并受最大嵌套/展开预算保护。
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

    // 构造 `(1 - p) * E_a + p * E_b` 并化简合并同类项
    let tmp = CssMathAst.init(alloc);
    const qa = cssMathCloneNodeInto(&tmp, &red_a.arena, red_a.layer_roots.items[0])?;
    const scaled_a = cssMathScaleNodeInPlace(&tmp, qa, 1.0 - p, opts.preserve_zero_terms)?;
    const qb = cssMathCloneNodeInto(&tmp, &red_b.arena, red_b.layer_roots.items[0])?;
    const scaled_b = cssMathScaleNodeInPlace(&tmp, qb, p, opts.preserve_zero_terms)?;
    const pair: [2]u32 = [scaled_a, scaled_b];
    const cstart = tmp.addChildren(pair[0..])?;
    const sum_id = tmp.addNode(CssMathNode{
        kind: .Sum,
        dim: .LengthPercentage,
        child_start: cstart,
        child_len: 2,
    })?;
    const simp_expr = cssMathSimplifyNodeInto(&out_cs.arena, &tmp, sum_id, opts.preserve_zero_terms)?;
    out_cs.layer_roots.push(simp_expr) catch return err.OutOfMemory;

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
