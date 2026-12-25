// lib/css/mathAstCore.cp
// Pure Safe CP Strict-RAII CSS Values Level 4 Typed Math AST Parser, Simplifier, Evaluator, Serializer & `calc()` Interpolation.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    CSS_MATH_AST_MAX_DEPTH,
    CSS_MATH_AST_MAX_NODES,
    CSS_MATH_AST_PI,
    CSS_MATH_AST_E,
    CSS_MATH_AST_EPS,
    CssMathAstError,
    CssMathDimension,
    CssMathUnit,
    CssMathTerm,
    CssMathOpFunc,
    CssMathAstRounding,
    CssMathNodeKind,
    CssMathNode,
    CssMathEvalContext,
    CssMathParseOptions,
    CssMathSerializeOptions,
    CssMathInterpOptions,
    cssMathAstEqlCI,
    cssMathAstIsWs,
    cssMathAstTrimWs,
    cssMathAstIsDigit,
    cssMathAstIsIdentStart,
    cssMathAstIsIdentChar,
    cssMathAstCmpAsciiLower,
    cssMathAstParseConstant,
    cssMathAstCleanFloat,
    cssMathAstAppendCanonicalFloat,
    cssMathAstEvalRound,
    cssMathAstEvalMod,
    cssMathAstEvalRem,
    cssMathAstEvalSign,
    cssMathAstEvalClamp,
} from "./mathUnits.cp";

// ============================================================================
// 3. CssMathAst (Strict-RAII Arena AST Container)
// ============================================================================

/// CSS Values 4/5 带类型数学表达式 AST（纯 Safe CP Strict-RAII Arena）
pub struct CssMathAst {
    pub alloc: std.mem.Allocator,
    pub nodes: ManagedVec<CssMathNode>,
    pub children: ManagedVec<u32>,
    pub root: u32 = 0,

    pub static fn init(alloc: std.mem.Allocator): CssMathAst {
        return CssMathAst{
            alloc: alloc,
            nodes: ManagedVec<CssMathNode>.init(alloc),
            children: ManagedVec<u32>.init(alloc),
            root: 0,
        };
    }

    ~init() {
        _.nodes.deinit();
        _.children.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn addNode(*_, node: CssMathNode): u32 ! CssMathAstError {
        if (_.nodes.len >= CSS_MATH_AST_MAX_NODES) {
            return err.ExpansionLimitExceeded;
        }
        const idx = _.nodes.len as u32;
        _.nodes.push(node) catch return err.OutOfMemory;
        return idx;
    }

    pub fn addTerm(*_, value: f64, unit: CssMathUnit): u32 ! CssMathAstError {
        const canon_u = unit.canonicalUnit();
        const canon_v = value * unit.canonicalFactor();
        return _.addNode(CssMathNode{
            kind: .Term,
            dim: canon_u.dimension(),
            unit: canon_u,
            value: canon_v,
        });
    }

    pub fn addChildren(*_, ids: []const u32): u32 ! CssMathAstError {
        const start = _.children.len as u32;
        _.children.appendSlice(ids) catch return err.OutOfMemory;
        return start;
    }

    pub fn getNode(idx: u32): CssMathNode {
        return _.nodes.items[idx as usize];
    }

    pub fn nodeChildren(node: CssMathNode): []const u32 {
        if (node.child_len == 0) return &.{};
        const s = node.child_start as usize;
        const e = s + (node.child_len as usize);
        return _.children.items[s..e];
    }

    /// 解析任意 CSS 数学表达式（默认不允许 `size` 关键字，保留相对单位）
    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): CssMathAst ! CssMathAstError {
        return CssMathAst.parseWithOptions(alloc, raw, CssMathParseOptions{});
    }

    /// 按选项解析 CSS 数学表达式并执行规范化化简
    pub static fn parseWithOptions(
        alloc: std.mem.Allocator,
        raw: []const u8,
        opts: CssMathParseOptions,
    ): CssMathAst ! CssMathAstError {
        let ast = CssMathAst.init(alloc);
        let parser = TypedMathParser{
            src: raw,
            ast: &ast,
            opts: opts,
        };
        parser.skipWs();
        if (parser.pos >= parser.src.len) {
            return err.EmptyExpression;
        }
        const raw_root = parser.parseSum()?;
        parser.skipWs();
        if (parser.pos < parser.src.len) {
            return err.TrailingTokens;
        }
        ast.root = raw_root;
        return ast.simplify(alloc, false);
    }

    /// 返回根节点维度
    pub fn rootDimension(): CssMathDimension {
        if (_.nodes.len == 0) return .Number;
        return _.nodes.items[_.root as usize].dim;
    }

    /// 判断表达式是否为纯线性组合（单项或平坦 `Sum` of `Term`）
    pub fn isPureLinear(): bool {
        if (_.nodes.len == 0) return false;
        const n = _.getNode(_.root);
        if (n.kind == .Term) return true;
        if (n.kind == .Sum) {
            const kids = _.nodeChildren(n);
            for (cid of kids) {
                if (_.getNode(cid).kind != .Term) return false;
            }
            return true;
        }
        return false;
    }

    /// 如果根节点是单个 `Term`，返回该项，否则返回 `null`
    pub fn getSingleTerm(): CssMathTerm? {
        if (_.nodes.len == 0) return null;
        const n = _.getNode(_.root);
        if (n.kind == .Term) {
            return CssMathTerm{ value: n.value, unit: n.unit };
        }
        return null;
    }

    /// 判断整棵 AST 是否包含 `size` 关键字
    pub fn containsSizeKeyword(): bool {
        if (_.nodes.len == 0) return false;
        return _.subtreeContainsUnit(_.root, .Size);
    }

    /// 判断整棵 AST 是否包含 `%` 百分比项
    pub fn containsPercent(): bool {
        if (_.nodes.len == 0) return false;
        return _.subtreeContainsUnit(_.root, .Percent);
    }

    pub fn subtreeContainsUnit(idx: u32, target: CssMathUnit): bool {
        const n = _.getNode(idx);
        if (n.kind == .Term) return n.unit == target;
        const kids = _.nodeChildren(n);
        for (cid of kids) {
            if (_.subtreeContainsUnit(cid, target)) return true;
        }
        return false;
    }

    /// 提取纯线性组合的所有项（非纯线性时返回 `IncompatibleDimensions`）
    pub fn extractLinearTerms(alloc: std.mem.Allocator): ManagedVec<CssMathTerm> ! CssMathAstError {
        let out = ManagedVec<CssMathTerm>.init(alloc);
        if (_.nodes.len == 0) return out;
        const n = _.getNode(_.root);
        if (n.kind == .Term) {
            out.push(CssMathTerm{ value: n.value, unit: n.unit }) catch return err.OutOfMemory;
            return out;
        }
        if (n.kind == .Sum) {
            const kids = _.nodeChildren(n);
            for (cid of kids) {
                const kn = _.getNode(cid);
                if (kn.kind != .Term) return err.IncompatibleDimensions;
                out.push(CssMathTerm{ value: kn.value, unit: kn.unit }) catch return err.OutOfMemory;
            }
            return out;
        }
        return err.IncompatibleDimensions;
    }

    /// 规范化化简 AST（同类单位合并、标量分配律、常量函数折叠、CSS Values 4 规范排序）
    pub fn simplify(alloc: std.mem.Allocator, preserve_zero_terms: bool): CssMathAst ! CssMathAstError {
        let dst = CssMathAst.init(alloc);
        if (_.nodes.len == 0) return dst;
        dst.root = cssMathSimplifyNodeInto(&dst, &_, _.root, preserve_zero_terms)?;
        return dst;
    }

    /// 标量缩放 AST：`factor * self` 并规范化化简
    pub fn scale(alloc: std.mem.Allocator, factor: f64, preserve_zero_terms: bool): CssMathAst ! CssMathAstError {
        let dst = CssMathAst.init(alloc);
        if (_.nodes.len == 0) return dst;
        const copied = cssMathCloneNodeInto(&dst, &_, _.root)?;
        const scaled = cssMathScaleNodeInPlace(&dst, copied, factor, preserve_zero_terms)?;
        dst.root = cssMathSimplifyNodeInto(&dst, &dst, scaled, preserve_zero_terms)?;
        return dst;
    }

    /// 将 AST 中所有 `size` 关键字替换为 `replacement` 并规范化化简
    pub fn substituteSize(alloc: std.mem.Allocator, replacement: &CssMathAst): CssMathAst ! CssMathAstError {
        let dst = CssMathAst.init(alloc);
        if (_.nodes.len == 0) return dst;
        const sub_root = cssMathSubstituteSizeInto(&dst, &_, _.root, replacement, replacement.root)?;
        dst.root = cssMathSimplifyNodeInto(&dst, &dst, sub_root, false)?;
        return dst;
    }

    /// 在给定上下文下求值出像素/数值结果（长度/百分比/`size` 折算为 px；角度为 deg；时间为 s）
    pub fn evalPx(ctx: CssMathEvalContext): f64 ! CssMathAstError {
        if (_.nodes.len == 0) return err.EmptyExpression;
        const val = cssMathEvalNodeWithCtx(&_, _.root, ctx)?;
        return val;
    }

    /// `evalPx` 语义别名，适用于任意维度（Number/Angle/Time/Length）求值
    pub fn evalNumeric(ctx: CssMathEvalContext): f64 ! CssMathAstError {
        return _.evalPx(ctx);
    }

    /// 按默认 CSS Values 4 规则序列化为规范字符串（单项不加 `calc()`，多项包裹 `calc(...)`）
    pub fn serialize(&_, alloc: std.mem.Allocator): OwnedBytes ! CssMathAstError {
        return _.serializeWithOptions(alloc, CssMathSerializeOptions{});
    }

    /// 按自定义选项序列化 AST
    pub fn serializeWithOptions(
        &_,
        alloc: std.mem.Allocator,
        opts: CssMathSerializeOptions,
    ): OwnedBytes ! CssMathAstError {
        let out = OwnedBytes.init(alloc);
        if (_.nodes.len == 0) return out;
        cssMathSerializeRootNode(&out, _, _.root, opts)?;
        return out;
    }
}

// ============================================================================
// 4. Recursive-Descent Typed Math Expression Parser
// ============================================================================

struct TypedMathParser {
    src: []const u8,
    pos: usize = 0,
    depth: usize = 0,
    ast: *CssMathAst,
    opts: CssMathParseOptions,

    fn skipWs(*_) {
        while (_.pos < _.src.len && cssMathAstIsWs(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn parseSum(*_): u32 ! CssMathAstError {
        let terms = ManagedVec<u32>.init(_.ast.alloc);
        const first = _.parseProduct()?;
        let acc_dim = _.ast.getNode(first).dim;
        terms.push(first) catch return err.OutOfMemory;

        while (true) {
            _.skipWs();
            const ch = _.peek() ?? break;
            if (ch == '+' || ch == '-') {
                const is_sub = (ch == '-');
                _.pos += 1;
                let rhs = _.parseProduct()?;
                const rhs_dim = _.ast.getNode(rhs).dim;
                acc_dim = acc_dim.addResult(rhs_dim) ?? return err.IncompatibleDimensions;
                if (is_sub) {
                    rhs = _.makeNegate(rhs)?;
                }
                terms.push(rhs) catch return err.OutOfMemory;
            } else {
                break;
            }
        }

        if (terms.len == 1) {
            return terms.items[0];
        }
        const cstart = _.ast.addChildren(terms.asSlice())?;
        return _.ast.addNode(CssMathNode{
            kind: .Sum,
            dim: acc_dim,
            child_start: cstart,
            child_len: terms.len as u32,
        });
    }

    fn makeNegate(*_, child: u32): u32 ! CssMathAstError {
        const cn = _.ast.getNode(child);
        if (cn.kind == .Term) {
            return _.ast.addNode(CssMathNode{
                kind: .Term,
                dim: cn.dim,
                unit: cn.unit,
                value: -cn.value,
            });
        }
        const arr: [1]u32 = [child];
        const cstart = _.ast.addChildren(arr[0..])?;
        return _.ast.addNode(CssMathNode{
            kind: .Negate,
            dim: cn.dim,
            child_start: cstart,
            child_len: 1,
        });
    }

    fn parseProduct(*_): u32 ! CssMathAstError {
        let acc = _.parseUnary()?;
        while (true) {
            _.skipWs();
            const ch = _.peek() ?? break;
            if (ch == '*') {
                _.pos += 1;
                const rhs = _.parseUnary()?;
                const ln = _.ast.getNode(acc);
                const rn = _.ast.getNode(rhs);
                if (ln.dim != .Number && rn.dim != .Number) {
                    return err.IncompatibleDimensions;
                }
                const res_dim = if (ln.dim == .Number) rn.dim else ln.dim;
                const pair: [2]u32 = [acc, rhs];
                const cstart = _.ast.addChildren(pair[0..])?;
                acc = _.ast.addNode(CssMathNode{
                    kind: .Product,
                    dim: res_dim,
                    child_start: cstart,
                    child_len: 2,
                })?;
            } else if (ch == '/') {
                _.pos += 1;
                const rhs = _.parseUnary()?;
                const ln = _.ast.getNode(acc);
                const rn = _.ast.getNode(rhs);
                if (rn.dim == .Number) {
                    if (rn.kind == .Term && rn.value == 0.0) {
                        return err.DivisionByZero;
                    }
                    const pair: [2]u32 = [acc, rhs];
                    const cstart = _.ast.addChildren(pair[0..])?;
                    acc = _.ast.addNode(CssMathNode{
                        kind: .Quotient,
                        dim: ln.dim,
                        child_start: cstart,
                        child_len: 2,
                    })?;
                } else if (ln.kind == .Term && rn.kind == .Term && ln.unit == rn.unit && ln.unit != .Size) {
                    if (rn.value == 0.0) {
                        return err.DivisionByZero;
                    }
                    acc = _.ast.addTerm(ln.value / rn.value, .Number)?;
                } else {
                    return err.IncompatibleDimensions;
                }
            } else {
                break;
            }
        }
        return acc;
    }

    fn parseUnary(*_): u32 ! CssMathAstError {
        _.skipWs();
        const ch = _.peek() ?? return err.EmptyExpression;
        if (ch == '+') {
            _.pos += 1;
            return _.parseUnary();
        }
        if (ch == '-') {
            if (_.pos + 9 <= _.src.len && cssMathAstEqlCI(_.src[_.pos .. _.pos + 9], "-infinity")) {
                const after = _.pos + 9;
                if (after >= _.src.len || !cssMathAstIsIdentChar(_.src[after])) {
                    _.pos = after;
                    return _.ast.addTerm(-std.math.inf(f64), .Number);
                }
            }
            _.pos += 1;
            const inner = _.parseUnary()?;
            return _.makeNegate(inner);
        }
        return _.parsePrimary();
    }

    fn parseNumberWithUnit(*_): u32 ! CssMathAstError {
        const start = _.pos;
        let has_digit = false;
        while (_.pos < _.src.len && cssMathAstIsDigit(_.src[_.pos])) {
            has_digit = true;
            _.pos += 1;
        }
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            while (_.pos < _.src.len && cssMathAstIsDigit(_.src[_.pos])) {
                has_digit = true;
                _.pos += 1;
            }
        }
        if (!has_digit) return err.UnexpectedToken;

        // 可选科学计数法指数（确保不误吞 `1em`/`1ex` 单位）
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            let exp_pos = _.pos + 1;
            if (exp_pos < _.src.len && (_.src[exp_pos] == '+' || _.src[exp_pos] == '-')) {
                exp_pos += 1;
            }
            if (exp_pos < _.src.len && cssMathAstIsDigit(_.src[exp_pos])) {
                _.pos = exp_pos;
                while (_.pos < _.src.len && cssMathAstIsDigit(_.src[_.pos])) {
                    _.pos += 1;
                }
            }
        }

        const num_str = _.src[start.._.pos];
        const parsed = std.fmt.parseFloat(f64, num_str) catch return err.UnexpectedToken;

        if (ch := _.peek()) {
            if (ch == '%') {
                _.pos += 1;
                if (after := _.peek()) {
                    if (cssMathAstIsIdentStart(after) || cssMathAstIsDigit(after)) {
                        return err.UnknownUnit;
                    }
                }
                return _.ast.addTerm(parsed, .Percent);
            }
            if (cssMathAstIsIdentStart(ch)) {
                const ustart = _.pos;
                while (_.pos < _.src.len && (cssMathAstIsIdentStart(_.src[_.pos]) || cssMathAstIsDigit(_.src[_.pos]))) {
                    _.pos += 1;
                }
                const unit_raw = _.src[ustart.._.pos];
                const unit = CssMathUnit.parse(unit_raw) ?? return err.UnknownUnit;
                if (unit == .Size) return err.UnknownUnit;
                if (unit == .Em) {
                    if (em_px := _.opts.resolve_em_px) {
                        return _.ast.addTerm(parsed * em_px, .Px);
                    }
                } else if (unit == .Rem) {
                    if (rem_px := _.opts.resolve_rem_px) {
                        return _.ast.addTerm(parsed * rem_px, .Px);
                    }
                }
                return _.ast.addTerm(parsed, unit);
            }
        }
        return _.ast.addTerm(parsed, .Number);
    }

    fn parsePrimary(*_): u32 ! CssMathAstError {
        _.skipWs();
        if (_.depth >= _.opts.max_depth) return err.MaxDepthExceeded;
        const ch = _.peek() ?? return err.EmptyExpression;

        if (ch == '(') {
            _.pos += 1;
            _.depth += 1;
            const inner = _.parseSum()?;
            _.depth -= 1;
            _.skipWs();
            if ((_.peek() ?? 0) != ')') return err.UnclosedParen;
            _.pos += 1;
            return inner;
        }

        if (cssMathAstIsDigit(ch) || ch == '.') {
            return _.parseNumberWithUnit();
        }

        if (cssMathAstIsIdentStart(ch)) {
            const start = _.pos;
            while (_.pos < _.src.len && cssMathAstIsIdentChar(_.src[_.pos])) {
                _.pos += 1;
            }
            const ident = _.src[start.._.pos];
            if ((_.peek() ?? 0) == '(') {
                if (cssMathAstEqlCI(ident, "calc-size")) {
                    return err.NestedCalcSizeInExpr;
                }
                const fkind = CssMathOpFunc.parse(ident) ?? return err.UnknownFunction;
                _.pos += 1;
                _.depth += 1;
                const node_id = _.parseFunctionCall(fkind)?;
                _.depth -= 1;
                return node_id;
            }
            if (cssMathAstEqlCI(ident, "size")) {
                if (!_.opts.allow_size_keyword) {
                    return err.SizeKeywordNotAllowed;
                }
                return _.ast.addTerm(1.0, .Size);
            }
            if (cval := cssMathAstParseConstant(ident)) {
                return _.ast.addTerm(cval, .Number);
            }
            return err.UnknownConstant;
        }

        return err.UnexpectedToken;
    }

    fn parseArgNodes(*_, args: *ManagedVec<u32>): void ! CssMathAstError {
        _.skipWs();
        if ((_.peek() ?? 0) == ')') {
            _.pos += 1;
            return;
        }
        while (true) {
            const arg_id = _.parseSum()?;
            args.push(arg_id) catch return err.OutOfMemory;
            _.skipWs();
            const ch = _.peek() ?? return err.UnclosedParen;
            if (ch == ',') {
                _.pos += 1;
                continue;
            }
            if (ch == ')') {
                _.pos += 1;
                return;
            }
            return err.UnclosedParen;
        }
    }

    fn parseRoundCall(*_): u32 ! CssMathAstError {
        _.skipWs();
        let strategy = CssMathAstRounding.Nearest;
        const saved = _.pos;
        if (_.pos < _.src.len && cssMathAstIsIdentStart(_.src[_.pos])) {
            while (_.pos < _.src.len && cssMathAstIsIdentChar(_.src[_.pos])) {
                _.pos += 1;
            }
            const ident = _.src[saved.._.pos];
            _.skipWs();
            if ((_.peek() ?? 0) == ',') {
                if (st := CssMathAstRounding.parse(ident)) {
                    strategy = st;
                    _.pos += 1;
                } else if (cssMathAstParseConstant(ident) != null || (_.opts.allow_size_keyword && cssMathAstEqlCI(ident, "size"))) {
                    _.pos = saved;
                } else {
                    return err.InvalidRoundingStrategy;
                }
            } else {
                _.pos = saved;
            }
        }

        let args = ManagedVec<u32>.init(_.ast.alloc);
        _.parseArgNodes(&args)?;
        if (args.len != 1 && args.len != 2) return err.InvalidArity;
        let res_dim = _.ast.getNode(args.items[0]).dim;
        if (args.len == 2) {
            res_dim = res_dim.addResult(_.ast.getNode(args.items[1]).dim) ?? return err.IncompatibleDimensions;
        } else {
            if (res_dim != .Number) return err.InvalidArity;
        }
        const cstart = _.ast.addChildren(args.asSlice())?;
        return _.ast.addNode(CssMathNode{
            kind: .Func,
            dim: res_dim,
            func_kind: .Round,
            rounding: strategy,
            child_start: cstart,
            child_len: args.len as u32,
        });
    }

    fn parseFunctionCall(*_, kind: CssMathOpFunc): u32 ! CssMathAstError {
        if (kind == .Round) {
            return _.parseRoundCall();
        }
        let args = ManagedVec<u32>.init(_.ast.alloc);
        _.parseArgNodes(&args)?;

        switch (kind) {
            .Calc => {
                if (args.len != 1) return err.InvalidArity;
                return args.items[0];
            },
            .Min, .Max, .Hypot => {
                if (args.len < 1) return err.InvalidArity;
                let acc_dim = _.ast.getNode(args.items[0]).dim;
                for (i of 1..args.len) {
                    acc_dim = acc_dim.addResult(_.ast.getNode(args.items[i]).dim) ?? return err.IncompatibleDimensions;
                }
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: acc_dim,
                    func_kind: kind,
                    child_start: cstart,
                    child_len: args.len as u32,
                });
            },
            .Clamp => {
                if (args.len != 3) return err.InvalidArity;
                const d01 = _.ast.getNode(args.items[0]).dim.addResult(_.ast.getNode(args.items[1]).dim) ?? return err.IncompatibleDimensions;
                const d012 = d01.addResult(_.ast.getNode(args.items[2]).dim) ?? return err.IncompatibleDimensions;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: d012,
                    func_kind: .Clamp,
                    child_start: cstart,
                    child_len: 3,
                });
            },
            .Mod, .Rem => {
                if (args.len != 2) return err.InvalidArity;
                const d = _.ast.getNode(args.items[0]).dim.addResult(_.ast.getNode(args.items[1]).dim) ?? return err.IncompatibleDimensions;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: d,
                    func_kind: kind,
                    child_start: cstart,
                    child_len: 2,
                });
            },
            .Abs => {
                if (args.len != 1) return err.InvalidArity;
                const d = _.ast.getNode(args.items[0]).dim;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: d,
                    func_kind: .Abs,
                    child_start: cstart,
                    child_len: 1,
                });
            },
            .Sign => {
                if (args.len != 1) return err.InvalidArity;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: .Number,
                    func_kind: .Sign,
                    child_start: cstart,
                    child_len: 1,
                });
            },
            .Sin, .Cos, .Tan => {
                if (args.len != 1) return err.InvalidArity;
                const ad = _.ast.getNode(args.items[0]).dim;
                if (ad != .Number && ad != .Angle) return err.IncompatibleDimensions;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: .Number,
                    func_kind: kind,
                    child_start: cstart,
                    child_len: 1,
                });
            },
            .Asin, .Acos, .Atan => {
                if (args.len != 1) return err.InvalidArity;
                if (_.ast.getNode(args.items[0]).dim != .Number) return err.IncompatibleDimensions;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: .Angle,
                    func_kind: kind,
                    child_start: cstart,
                    child_len: 1,
                });
            },
            .Atan2 => {
                if (args.len != 2) return err.InvalidArity;
                const d0 = _.ast.getNode(args.items[0]).dim;
                const d1 = _.ast.getNode(args.items[1]).dim;
                if (!d0.canAdd(d1)) return err.IncompatibleDimensions;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: .Angle,
                    func_kind: .Atan2,
                    child_start: cstart,
                    child_len: 2,
                });
            },
            .Pow => {
                if (args.len != 2) return err.InvalidArity;
                if (_.ast.getNode(args.items[0]).dim != .Number || _.ast.getNode(args.items[1]).dim != .Number) {
                    return err.IncompatibleDimensions;
                }
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: .Number,
                    func_kind: .Pow,
                    child_start: cstart,
                    child_len: 2,
                });
            },
            .Sqrt, .Exp => {
                if (args.len != 1) return err.InvalidArity;
                if (_.ast.getNode(args.items[0]).dim != .Number) return err.IncompatibleDimensions;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: .Number,
                    func_kind: kind,
                    child_start: cstart,
                    child_len: 1,
                });
            },
            .Log => {
                if (args.len != 1 && args.len != 2) return err.InvalidArity;
                if (_.ast.getNode(args.items[0]).dim != .Number) return err.IncompatibleDimensions;
                if (args.len == 2 && _.ast.getNode(args.items[1]).dim != .Number) return err.IncompatibleDimensions;
                const cstart = _.ast.addChildren(args.asSlice())?;
                return _.ast.addNode(CssMathNode{
                    kind: .Func,
                    dim: .Number,
                    func_kind: .Log,
                    child_start: cstart,
                    child_len: args.len as u32,
                });
            },
            .Round => return err.InvalidArity,
        }
    }
}

// ============================================================================
// 5. AST Normalization, Distribution, Constant Folding & Substitution
// ============================================================================

pub fn cssMathCloneNodeInto(dst: *CssMathAst, src: &CssMathAst, idx: u32): u32 ! CssMathAstError {
    const n = src.getNode(idx);
    if (n.kind == .Term) {
        return dst.addNode(n);
    }
    let new_kids = ManagedVec<u32>.init(dst.alloc);
    for (ci of 0..(n.child_len as usize)) {
        const cid = src.children.items[(n.child_start as usize) + ci];
        const cloned = cssMathCloneNodeInto(dst, src, cid)?;
        new_kids.push(cloned) catch return err.OutOfMemory;
    }
    const cstart = dst.addChildren(new_kids.asSlice())?;
    return dst.addNode(CssMathNode{
        kind: n.kind,
        dim: n.dim,
        unit: n.unit,
        value: n.value,
        func_kind: n.func_kind,
        rounding: n.rounding,
        child_start: cstart,
        child_len: new_kids.len as u32,
    });
}

pub fn cssMathScaleNodeInPlace(
    ast: *CssMathAst,
    idx: u32,
    factor: f64,
    preserve_zero_terms: bool,
): u32 ! CssMathAstError {
    return cssMathScaleNodeWithMode(ast, idx, factor, preserve_zero_terms, true);
}

pub fn cssMathScaleNodeWithMode(
    ast: *CssMathAst,
    idx: u32,
    factor: f64,
    preserve_zero_terms: bool,
    distribute_sums: bool,
): u32 ! CssMathAstError {
    const n = ast.getNode(idx);
    if (n.kind == .Term) {
        return ast.addNode(CssMathNode{
            kind: .Term,
            dim: n.dim,
            unit: n.unit,
            value: cssMathAstCleanFloat(n.value * factor),
        });
    }
    if (n.kind == .Sum) {
        if (distribute_sums) {
            let new_kids = ManagedVec<u32>.init(ast.alloc);
            for (ci of 0..(n.child_len as usize)) {
                const cid = ast.children.items[(n.child_start as usize) + ci];
                const sk = cssMathScaleNodeWithMode(ast, cid, factor, preserve_zero_terms, true)?;
                new_kids.push(sk) catch return err.OutOfMemory;
            }
            const cstart = ast.addChildren(new_kids.asSlice())?;
            return ast.addNode(CssMathNode{
                kind: .Sum,
                dim: n.dim,
                child_start: cstart,
                child_len: new_kids.len as u32,
            });
        }
        if (@abs(factor - 1.0) < CSS_MATH_AST_EPS) {
            return idx;
        }
        if (@abs(factor) < CSS_MATH_AST_EPS && !std.math.isNan(factor)) {
            return ast.addTerm(0.0, .Size);
        }
        const fnode = ast.addTerm(cssMathAstCleanFloat(factor), .Number)?;
        const pair: [2]u32 = [fnode, idx];
        const cstart = ast.addChildren(pair[0..])?;
        return ast.addNode(CssMathNode{
            kind: .Product,
            dim: n.dim,
            child_start: cstart,
            child_len: 2,
        });
    }
    if (n.kind == .Negate) {
        const c0 = ast.children.items[n.child_start as usize];
        return cssMathScaleNodeWithMode(ast, c0, -factor, preserve_zero_terms, distribute_sums);
    }
    if (@abs(factor - 1.0) < CSS_MATH_AST_EPS) {
        return idx;
    }
    if (n.kind == .Product && n.child_len == 2) {
        const c0 = ast.children.items[n.child_start as usize];
        const c1 = ast.children.items[(n.child_start as usize) + 1];
        const k0 = ast.getNode(c0);
        if (k0.kind == .Term && k0.unit == .Number) {
            const new_c = cssMathAstCleanFloat(k0.value * factor);
            if (@abs(new_c - 1.0) < CSS_MATH_AST_EPS) {
                return c1;
            }
            if (!distribute_sums && @abs(new_c) < CSS_MATH_AST_EPS && !std.math.isNan(new_c)) {
                return ast.addTerm(0.0, .Size);
            }
            const cnode = ast.addTerm(new_c, .Number)?;
            const pair: [2]u32 = [cnode, c1];
            const cstart = ast.addChildren(pair[0..])?;
            return ast.addNode(CssMathNode{
                kind: .Product,
                dim: n.dim,
                child_start: cstart,
                child_len: 2,
            });
        }
    }
    if (!preserve_zero_terms && @abs(factor) < CSS_MATH_AST_EPS && !std.math.isNan(factor)) {
        const zunit = defaultZeroUnitForDim(n.dim);
        return ast.addTerm(0.0, zunit);
    }
    const fnode = ast.addTerm(cssMathAstCleanFloat(factor), .Number)?;
    const pair: [2]u32 = [fnode, idx];
    const cstart = ast.addChildren(pair[0..])?;
    return ast.addNode(CssMathNode{
        kind: .Product,
        dim: n.dim,
        child_start: cstart,
        child_len: 2,
    });
}

fn defaultZeroUnitForDim(dim: CssMathDimension): CssMathUnit {
    return switch (dim) {
        .Number => .Number,
        .Percent => .Percent,
        .Length, .LengthPercentage, .CalcSizeKeyword => .Px,
        .Angle => .Deg,
        .Time => .S,
        .Frequency => .Hz,
        .Resolution => .Dppx,
        .Flex => .Fr,
    };
}

fn nodeSortRank(n: CssMathNode): u8 {
    return switch (n.kind) {
        .Term => n.unit.sortRank(),
        .Func => 4,
        else => 5,
    };
}

fn nodeSortBefore(ast: &CssMathAst, a_id: u32, b_id: u32): bool {
    const a = ast.getNode(a_id);
    const b = ast.getNode(b_id);
    const ra = nodeSortRank(a);
    const rb = nodeSortRank(b);
    if (ra != rb) return ra < rb;
    if (ra == 2) {
        return cssMathAstCmpAsciiLower(a.unit.asStr(), b.unit.asStr()) < 0;
    }
    return false;
}

fn collectFlatSumChildren(
    dst: *CssMathAst,
    src: &CssMathAst,
    idx: u32,
    preserve_zero_terms: bool,
    distribute_sums: bool,
    out_terms: *ManagedVec<CssMathTerm>,
    out_others: *ManagedVec<u32>,
): void ! CssMathAstError {
    const simp_id = cssMathSimplifyNodeWithMode(dst, src, idx, preserve_zero_terms, distribute_sums)?;
    const sn = dst.getNode(simp_id);
    if (sn.kind == .Sum) {
        const kids = dst.nodeChildren(sn);
        for (cid of kids) {
            const kn = dst.getNode(cid);
            if (kn.kind == .Term) {
                mergeLinearTerm(out_terms, CssMathTerm{ value: kn.value, unit: kn.unit })?;
            } else {
                out_others.push(cid) catch return err.OutOfMemory;
            }
        }
        return;
    }
    if (sn.kind == .Term) {
        mergeLinearTerm(out_terms, CssMathTerm{ value: sn.value, unit: sn.unit })?;
        return;
    }
    out_others.push(simp_id) catch return err.OutOfMemory;
}

fn mergeLinearTerm(terms: *ManagedVec<CssMathTerm>, term: CssMathTerm): void ! CssMathAstError {
    for (i of 0..terms.len) {
        if (terms.items[i].unit == term.unit) {
            terms.items[i].value = cssMathAstCleanFloat(terms.items[i].value + term.value);
            return;
        }
    }
    terms.push(CssMathTerm{ value: cssMathAstCleanFloat(term.value), unit: term.unit }) catch return err.OutOfMemory;
}

fn foldFuncNode(
    dst: *CssMathAst,
    kind: CssMathOpFunc,
    rounding: CssMathAstRounding,
    dim: CssMathDimension,
    args: []const u32,
): u32? ! CssMathAstError {
    if (args.len == 0) return null;

    // 确认所有参数均为单一 Term 且单位一致（或三角/指数纯数值）
    let all_terms = true;
    for (aid of args) {
        if (dst.getNode(aid).kind != .Term) {
            all_terms = false;
            break;
        }
    }
    if (!all_terms) return null;

    const first = dst.getNode(args[0]);
    let same_unit = true;
    for (i of 1..args.len) {
        if (dst.getNode(args[i]).unit != first.unit) {
            same_unit = false;
            break;
        }
    }

    switch (kind) {
        .Min => {
            if (!same_unit || first.unit == .Size) return null;
            let best = first.value;
            for (i of 1..args.len) {
                const v = dst.getNode(args[i]).value;
                if (std.math.isNan(v)) {
                    const tid = dst.addTerm(v, first.unit)?;
                    return tid;
                }
                if (v < best) best = v;
            }
            const tid = dst.addTerm(best, first.unit)?;
            return tid;
        },
        .Max => {
            if (!same_unit || first.unit == .Size) return null;
            let best = first.value;
            for (i of 1..args.len) {
                const v = dst.getNode(args[i]).value;
                if (std.math.isNan(v)) {
                    const tid = dst.addTerm(v, first.unit)?;
                    return tid;
                }
                if (v > best) best = v;
            }
            const tid = dst.addTerm(best, first.unit)?;
            return tid;
        },
        .Clamp => {
            if (!same_unit || first.unit == .Size || args.len != 3) return null;
            const v0 = dst.getNode(args[0]).value;
            const v1 = dst.getNode(args[1]).value;
            const v2 = dst.getNode(args[2]).value;
            const tid = dst.addTerm(cssMathAstEvalClamp(v0, v1, v2), first.unit)?;
            return tid;
        },
        .Round => {
            if (first.unit == .Size) return null;
            if (args.len == 1 && first.unit == .Number) {
                const r = cssMathAstEvalRound(rounding, first.value, 1.0)?;
                const tid = dst.addTerm(r, .Number)?;
                return tid;
            }
            if (args.len == 2 && same_unit) {
                const r = cssMathAstEvalRound(rounding, first.value, dst.getNode(args[1]).value)?;
                const tid = dst.addTerm(r, first.unit)?;
                return tid;
            }
            return null;
        },
        .Mod => {
            if (!same_unit || first.unit == .Size || args.len != 2) return null;
            const r = cssMathAstEvalMod(first.value, dst.getNode(args[1]).value)?;
            const tid = dst.addTerm(r, first.unit)?;
            return tid;
        },
        .Rem => {
            if (!same_unit || first.unit == .Size || args.len != 2) return null;
            const r = cssMathAstEvalRem(first.value, dst.getNode(args[1]).value)?;
            const tid = dst.addTerm(r, first.unit)?;
            return tid;
        },
        .Abs => {
            if (first.unit == .Size) return null;
            const tid = dst.addTerm(@abs(first.value), first.unit)?;
            return tid;
        },
        .Sign => {
            if (first.unit == .Size) return null;
            const tid = dst.addTerm(cssMathAstEvalSign(first.value), .Number)?;
            return tid;
        },
        .Sin, .Cos, .Tan => {
            if (first.unit != .Number && first.unit != .Deg) return null;
            const rad = if (first.unit == .Deg) first.value * (CSS_MATH_AST_PI / 180.0) else first.value;
            const res = switch (kind) {
                .Sin => std.math.sin(rad),
                .Cos => std.math.cos(rad),
                .Tan => std.math.tan(rad),
                else => 0.0,
            };
            const tid = dst.addTerm(cssMathAstCleanFloat(res), .Number)?;
            return tid;
        },
        .Asin, .Acos, .Atan => {
            if (first.unit != .Number) return null;
            if ((kind == .Asin || kind == .Acos) && (first.value < -1.0 || first.value > 1.0)) {
                return err.DomainError;
            }
            const rad = switch (kind) {
                .Asin => std.math.asin(first.value),
                .Acos => std.math.acos(first.value),
                .Atan => std.math.atan(first.value),
                else => 0.0,
            };
            const tid = dst.addTerm(cssMathAstCleanFloat(rad * (180.0 / CSS_MATH_AST_PI)), .Deg)?;
            return tid;
        },
        .Atan2 => {
            if (!same_unit || first.unit == .Size || args.len != 2) return null;
            const rad = std.math.atan2(first.value, dst.getNode(args[1]).value);
            const tid = dst.addTerm(cssMathAstCleanFloat(rad * (180.0 / CSS_MATH_AST_PI)), .Deg)?;
            return tid;
        },
        .Pow => {
            if (args.len != 2 || first.unit != .Number || dst.getNode(args[1]).unit != .Number) return null;
            const tid = dst.addTerm(cssMathAstCleanFloat(std.math.pow(f64, first.value, dst.getNode(args[1]).value)), .Number)?;
            return tid;
        },
        .Sqrt => {
            if (first.unit != .Number) return null;
            if (first.value < 0.0) return err.DomainError;
            const tid = dst.addTerm(cssMathAstCleanFloat(std.math.sqrt(first.value)), .Number)?;
            return tid;
        },
        .Hypot => {
            if (!same_unit || first.unit == .Size) return null;
            let sum_sq: f64 = 0.0;
            for (aid of args) {
                const v = dst.getNode(aid).value;
                sum_sq += v * v;
            }
            const tid = dst.addTerm(cssMathAstCleanFloat(std.math.sqrt(sum_sq)), first.unit)?;
            return tid;
        },
        .Log => {
            if (first.unit != .Number) return null;
            if (first.value <= 0.0) return err.DomainError;
            const ln_x = std.math.log(f64, CSS_MATH_AST_E, first.value);
            if (args.len == 2) {
                const b = dst.getNode(args[1]).value;
                if (b <= 0.0 || b == 1.0) return err.DomainError;
                const tid = dst.addTerm(cssMathAstCleanFloat(ln_x / std.math.log(f64, CSS_MATH_AST_E, b)), .Number)?;
                return tid;
            }
            const tid = dst.addTerm(cssMathAstCleanFloat(ln_x), .Number)?;
            return tid;
        },
        .Exp => {
            if (first.unit != .Number) return null;
            const tid = dst.addTerm(cssMathAstCleanFloat(std.math.exp(first.value)), .Number)?;
            return tid;
        },
        .Calc => return args[0],
    }
    * = dim;
    return null;
}

pub fn cssMathSimplifyNodeInto(
    dst: *CssMathAst,
    src: &CssMathAst,
    idx: u32,
    preserve_zero_terms: bool,
): u32 ! CssMathAstError {
    return cssMathSimplifyNodeWithMode(dst, src, idx, preserve_zero_terms, true);
}

pub fn cssMathSimplifyNodeWithMode(
    dst: *CssMathAst,
    src: &CssMathAst,
    idx: u32,
    preserve_zero_terms: bool,
    distribute_sums: bool,
): u32 ! CssMathAstError {
    const n = src.getNode(idx);
    switch (n.kind) {
        .Term => {
            const canon_u = n.unit.canonicalUnit();
            const canon_v = cssMathAstCleanFloat(n.value * n.unit.canonicalFactor());
            return dst.addNode(CssMathNode{
                kind: .Term,
                dim: canon_u.dimension(),
                unit: canon_u,
                value: canon_v,
            });
        },
        .Negate => {
            const c0 = src.children.items[n.child_start as usize];
            const inner = cssMathSimplifyNodeWithMode(dst, src, c0, preserve_zero_terms, distribute_sums)?;
            return cssMathScaleNodeWithMode(dst, inner, -1.0, preserve_zero_terms, distribute_sums);
        },
        .Product => {
            const c0 = src.children.items[n.child_start as usize];
            const c1 = src.children.items[(n.child_start as usize) + 1];
            const lhs = cssMathSimplifyNodeWithMode(dst, src, c0, preserve_zero_terms, distribute_sums)?;
            const rhs = cssMathSimplifyNodeWithMode(dst, src, c1, preserve_zero_terms, distribute_sums)?;
            const ln = dst.getNode(lhs);
            const rn = dst.getNode(rhs);

            if (ln.kind == .Term && ln.unit == .Number) {
                const scaled = cssMathScaleNodeWithMode(dst, rhs, ln.value, preserve_zero_terms, distribute_sums)?;
                if (distribute_sums && (rn.kind == .Sum || rn.kind == .Negate)) {
                    return cssMathSimplifyNodeWithMode(dst, dst, scaled, preserve_zero_terms, true);
                }
                return scaled;
            }
            if (rn.kind == .Term && rn.unit == .Number) {
                const scaled = cssMathScaleNodeWithMode(dst, lhs, rn.value, preserve_zero_terms, distribute_sums)?;
                if (distribute_sums && (ln.kind == .Sum || ln.kind == .Negate)) {
                    return cssMathSimplifyNodeWithMode(dst, dst, scaled, preserve_zero_terms, true);
                }
                return scaled;
            }
            const pair: [2]u32 = [lhs, rhs];
            const cstart = dst.addChildren(pair[0..])?;
            return dst.addNode(CssMathNode{
                kind: .Product,
                dim: n.dim,
                child_start: cstart,
                child_len: 2,
            });
        },
        .Quotient => {
            const c0 = src.children.items[n.child_start as usize];
            const c1 = src.children.items[(n.child_start as usize) + 1];
            const lhs = cssMathSimplifyNodeWithMode(dst, src, c0, preserve_zero_terms, distribute_sums)?;
            const rhs = cssMathSimplifyNodeWithMode(dst, src, c1, preserve_zero_terms, distribute_sums)?;
            const ln = dst.getNode(lhs);
            const rn = dst.getNode(rhs);

            if (rn.kind == .Term && rn.unit == .Number) {
                if (rn.value == 0.0) return err.DivisionByZero;
                const scaled = cssMathScaleNodeWithMode(dst, lhs, 1.0 / rn.value, preserve_zero_terms, distribute_sums)?;
                if (distribute_sums && (ln.kind == .Sum || ln.kind == .Negate)) {
                    return cssMathSimplifyNodeWithMode(dst, dst, scaled, preserve_zero_terms, true);
                }
                return scaled;
            }
            if (ln.kind == .Term && rn.kind == .Term && ln.unit == rn.unit && ln.unit != .Size) {
                if (rn.value == 0.0) return err.DivisionByZero;
                return dst.addTerm(cssMathAstCleanFloat(ln.value / rn.value), .Number);
            }
            const pair: [2]u32 = [lhs, rhs];
            const cstart = dst.addChildren(pair[0..])?;
            return dst.addNode(CssMathNode{
                kind: .Quotient,
                dim: n.dim,
                child_start: cstart,
                child_len: 2,
            });
        },
        .Sum => {
            let terms = ManagedVec<CssMathTerm>.init(dst.alloc);
            let others = ManagedVec<u32>.init(dst.alloc);
            for (ci of 0..(n.child_len as usize)) {
                const cid = src.children.items[(n.child_start as usize) + ci];
                collectFlatSumChildren(dst, src, cid, preserve_zero_terms, distribute_sums, &terms, &others)?;
            }

            let final_ids = ManagedVec<u32>.init(dst.alloc);
            let first_zero_unit: CssMathUnit? = null;
            let has_px_term = false;
            for (i of 0..terms.len) {
                if (terms.items[i].unit == .Px) {
                    has_px_term = true;
                    break;
                }
            }

            for (i of 0..terms.len) {
                const t = terms.items[i];
                if (first_zero_unit == null) {
                    first_zero_unit = t.unit;
                }
                const is_zero = !std.math.isNan(t.value) && !std.math.isInf(t.value) && @abs(t.value) < CSS_MATH_AST_EPS;
                if (is_zero) {
                    // `0 * size` 永不保留为冗余项；
                    // `0<相对长度>`（如 `0em`）在同和已含 `px` 时折并省略（`0em + 50px` -> `50px`）；
                    // `0%` 与 `0px` 在 `preserve_zero_terms` 模式下保留（对齐 WPT `calc(0% + 50px)` / `0px + (1.5 * size)`）。
                    const drop_zero_rel_len = has_px_term && t.unit.isRelativeLength();
                    if (preserve_zero_terms && t.unit != .Size && !drop_zero_rel_len) {
                        const tid = dst.addNode(CssMathNode{
                            kind: .Term,
                            dim: t.unit.dimension(),
                            unit: t.unit,
                            value: 0.0,
                        })?;
                        final_ids.push(tid) catch return err.OutOfMemory;
                    }
                } else {
                    const tid = dst.addNode(CssMathNode{
                        kind: .Term,
                        dim: t.unit.dimension(),
                        unit: t.unit,
                        value: t.value,
                    })?;
                    final_ids.push(tid) catch return err.OutOfMemory;
                }
            }

            for (oid of others.asSlice()) {
                final_ids.push(oid) catch return err.OutOfMemory;
            }

            if (final_ids.len == 0) {
                const zu = first_zero_unit ?? defaultZeroUnitForDim(n.dim);
                const actual_u = if (zu == .Size) .Px else zu;
                return dst.addTerm(0.0, actual_u);
            }

            // 插入排序确保 CSS Values 4 §10.8.1 规范顺序且保持非 Term 节点稳定顺序
            for (i of 1..final_ids.len) {
                const key = final_ids.items[i];
                let j = i;
                while (j > 0 && nodeSortBefore(dst, key, final_ids.items[j - 1])) {
                    final_ids.items[j] = final_ids.items[j - 1];
                    j -= 1;
                }
                final_ids.items[j] = key;
            }

            if (final_ids.len == 1) {
                return final_ids.items[0];
            }

            let sum_dim = dst.getNode(final_ids.items[0]).dim;
            for (i of 1..final_ids.len) {
                sum_dim = sum_dim.addResult(dst.getNode(final_ids.items[i]).dim) ?? n.dim;
            }
            const cstart = dst.addChildren(final_ids.asSlice())?;
            return dst.addNode(CssMathNode{
                kind: .Sum,
                dim: sum_dim,
                child_start: cstart,
                child_len: final_ids.len as u32,
            });
        },
        .Func => {
            let simp_args = ManagedVec<u32>.init(dst.alloc);
            for (ci of 0..(n.child_len as usize)) {
                const cid = src.children.items[(n.child_start as usize) + ci];
                const sa = cssMathSimplifyNodeWithMode(dst, src, cid, false, distribute_sums)?;
                simp_args.push(sa) catch return err.OutOfMemory;
            }
            const folded = foldFuncNode(dst, n.func_kind, n.rounding, n.dim, simp_args.asSlice())?;
            if (fid := folded) {
                return fid;
            }
            const cstart = dst.addChildren(simp_args.asSlice())?;
            return dst.addNode(CssMathNode{
                kind: .Func,
                dim: n.dim,
                func_kind: n.func_kind,
                rounding: n.rounding,
                child_start: cstart,
                child_len: simp_args.len as u32,
            });
        },
    }
}

pub fn cssMathSubstituteSizeInto(
    dst: *CssMathAst,
    src: &CssMathAst,
    idx: u32,
    rep_ast: &CssMathAst,
    rep_root: u32,
): u32 ! CssMathAstError {
    return cssMathSubstituteSizeWithMode(dst, src, idx, rep_ast, rep_root, true);
}

pub fn cssMathSubstituteSizeWithMode(
    dst: *CssMathAst,
    src: &CssMathAst,
    idx: u32,
    rep_ast: &CssMathAst,
    rep_root: u32,
    distribute_sums: bool,
): u32 ! CssMathAstError {
    const n = src.getNode(idx);
    if (n.kind == .Term) {
        if (n.unit == .Size) {
            const rep_copy = cssMathCloneNodeInto(dst, rep_ast, rep_root)?;
            if (@abs(n.value - 1.0) < CSS_MATH_AST_EPS) {
                return rep_copy;
            }
            return cssMathScaleNodeWithMode(dst, rep_copy, n.value, false, distribute_sums);
        }
        return dst.addNode(n);
    }
    let new_kids = ManagedVec<u32>.init(dst.alloc);
    for (ci of 0..(n.child_len as usize)) {
        const cid = src.children.items[(n.child_start as usize) + ci];
        const sk = cssMathSubstituteSizeWithMode(dst, src, cid, rep_ast, rep_root, distribute_sums)?;
        new_kids.push(sk) catch return err.OutOfMemory;
    }
    const cstart = dst.addChildren(new_kids.asSlice())?;
    let res_dim = n.dim;
    if (n.kind == .Sum && new_kids.len > 0) {
        res_dim = dst.getNode(new_kids.items[0]).dim;
        for (i of 1..new_kids.len) {
            res_dim = res_dim.addResult(dst.getNode(new_kids.items[i]).dim) ?? res_dim;
        }
    } else if (n.kind == .Negate && new_kids.len == 1) {
        res_dim = dst.getNode(new_kids.items[0]).dim;
    }
    return dst.addNode(CssMathNode{
        kind: n.kind,
        dim: res_dim,
        unit: n.unit,
        value: n.value,
        func_kind: n.func_kind,
        rounding: n.rounding,
        child_start: cstart,
        child_len: new_kids.len as u32,
    });
}

// ============================================================================
// 6. AST Evaluation (to f64 pixels / canonical units)
// ============================================================================

fn evalTermWithCtx(t: CssMathNode, ctx: CssMathEvalContext): f64 ! CssMathAstError {
    return switch (t.unit) {
        .Number, .Px, .Deg, .S, .Hz, .Dppx, .Fr => t.value,
        .Cm, .Mm, .Q, .In, .Pt, .Pc, .Rad, .Grad, .Turn, .Ms, .Khz, .Dpi, .Dpcm, .X =>
            t.value * t.unit.canonicalFactor(),
        .Percent => if (ctx.has_percent_base) (t.value / 100.0) * ctx.percent_base_px else return err.NotEvaluatable,
        .Size => t.value * ctx.basis_px,
        .Em => t.value * ctx.font_size_px,
        .Rem => t.value * ctx.root_font_size_px,
        .Ex, .Ch => t.value * ctx.font_size_px * 0.5,
        .Rex, .Rch => t.value * ctx.root_font_size_px * 0.5,
        .Cap => t.value * ctx.font_size_px * 0.7,
        .Rcap => t.value * ctx.root_font_size_px * 0.7,
        .Ic => t.value * ctx.font_size_px,
        .Ric => t.value * ctx.root_font_size_px,
        .Lh => t.value * ctx.font_size_px * 1.2,
        .Rlh => t.value * ctx.root_font_size_px * 1.2,
        .Vw, .Svw, .Lvw, .Dvw, .Vi => (t.value / 100.0) * ctx.viewport_width_px,
        .Vh, .Svh, .Lvh, .Dvh, .Vb => (t.value / 100.0) * ctx.viewport_height_px,
        .Vmin => (t.value / 100.0) * @min(ctx.viewport_width_px, ctx.viewport_height_px),
        .Vmax => (t.value / 100.0) * @max(ctx.viewport_width_px, ctx.viewport_height_px),
        .Cqw, .Cqi => (t.value / 100.0) * ctx.container_width_px,
        .Cqh, .Cqb => (t.value / 100.0) * ctx.container_height_px,
        .Cqmin => (t.value / 100.0) * @min(ctx.container_width_px, ctx.container_height_px),
        .Cqmax => (t.value / 100.0) * @max(ctx.container_width_px, ctx.container_height_px),
    };
}

pub fn cssMathEvalNodeWithCtx(ast: &CssMathAst, idx: u32, ctx: CssMathEvalContext): f64 ! CssMathAstError {
    const n = ast.getNode(idx);
    switch (n.kind) {
        .Term => return evalTermWithCtx(n, ctx),
        .Negate => {
            const kids = ast.nodeChildren(n);
            return -(cssMathEvalNodeWithCtx(ast, kids[0], ctx)?);
        },
        .Sum => {
            const kids = ast.nodeChildren(n);
            let acc: f64 = 0.0;
            for (cid of kids) {
                acc += cssMathEvalNodeWithCtx(ast, cid, ctx)?;
            }
            return acc;
        },
        .Product => {
            const kids = ast.nodeChildren(n);
            let acc: f64 = 1.0;
            for (cid of kids) {
                acc *= cssMathEvalNodeWithCtx(ast, cid, ctx)?;
            }
            return acc;
        },
        .Quotient => {
            const kids = ast.nodeChildren(n);
            const lhs = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
            const rhs = cssMathEvalNodeWithCtx(ast, kids[1], ctx)?;
            if (rhs == 0.0) return err.DivisionByZero;
            return lhs / rhs;
        },
        .Func => {
            const kids = ast.nodeChildren(n);
            switch (n.func_kind) {
                .Calc => return cssMathEvalNodeWithCtx(ast, kids[0], ctx),
                .Min => {
                    let best = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    for (i of 1..kids.len) {
                        const v = cssMathEvalNodeWithCtx(ast, kids[i], ctx)?;
                        if (std.math.isNan(v)) return v;
                        if (v < best) best = v;
                    }
                    return best;
                },
                .Max => {
                    let best = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    for (i of 1..kids.len) {
                        const v = cssMathEvalNodeWithCtx(ast, kids[i], ctx)?;
                        if (std.math.isNan(v)) return v;
                        if (v > best) best = v;
                    }
                    return best;
                },
                .Clamp => {
                    const v0 = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    const v1 = cssMathEvalNodeWithCtx(ast, kids[1], ctx)?;
                    const v2 = cssMathEvalNodeWithCtx(ast, kids[2], ctx)?;
                    return cssMathAstEvalClamp(v0, v1, v2);
                },
                .Round => {
                    const v0 = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    const step = if (kids.len == 2) cssMathEvalNodeWithCtx(ast, kids[1], ctx)? else 1.0;
                    return cssMathAstEvalRound(n.rounding, v0, step);
                },
                .Mod => {
                    const v0 = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    const v1 = cssMathEvalNodeWithCtx(ast, kids[1], ctx)?;
                    return cssMathAstEvalMod(v0, v1);
                },
                .Rem => {
                    const v0 = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    const v1 = cssMathEvalNodeWithCtx(ast, kids[1], ctx)?;
                    return cssMathAstEvalRem(v0, v1);
                },
                .Abs => return @abs(cssMathEvalNodeWithCtx(ast, kids[0], ctx)?),
                .Sign => return cssMathAstEvalSign(cssMathEvalNodeWithCtx(ast, kids[0], ctx)?),
                .Sin, .Cos, .Tan => {
                    const v = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    const rad = if (ast.getNode(kids[0]).dim == .Angle) v * (CSS_MATH_AST_PI / 180.0) else v;
                    return switch (n.func_kind) {
                        .Sin => std.math.sin(rad),
                        .Cos => std.math.cos(rad),
                        .Tan => std.math.tan(rad),
                        else => 0.0,
                    };
                },
                .Asin, .Acos, .Atan => {
                    const v = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    if ((n.func_kind == .Asin || n.func_kind == .Acos) && (v < -1.0 || v > 1.0)) {
                        return err.DomainError;
                    }
                    const rad = switch (n.func_kind) {
                        .Asin => std.math.asin(v),
                        .Acos => std.math.acos(v),
                        .Atan => std.math.atan(v),
                        else => 0.0,
                    };
                    return rad * (180.0 / CSS_MATH_AST_PI);
                },
                .Atan2 => {
                    const y = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    const x = cssMathEvalNodeWithCtx(ast, kids[1], ctx)?;
                    return std.math.atan2(y, x) * (180.0 / CSS_MATH_AST_PI);
                },
                .Pow => {
                    const a = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    const b = cssMathEvalNodeWithCtx(ast, kids[1], ctx)?;
                    return std.math.pow(f64, a, b);
                },
                .Sqrt => {
                    const v = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    if (v < 0.0) return err.DomainError;
                    return std.math.sqrt(v);
                },
                .Hypot => {
                    let sum_sq: f64 = 0.0;
                    for (cid of kids) {
                        const v = cssMathEvalNodeWithCtx(ast, cid, ctx)?;
                        sum_sq += v * v;
                    }
                    return std.math.sqrt(sum_sq);
                },
                .Log => {
                    const x = cssMathEvalNodeWithCtx(ast, kids[0], ctx)?;
                    if (x <= 0.0) return err.DomainError;
                    const ln_x = std.math.log(f64, CSS_MATH_AST_E, x);
                    if (kids.len == 2) {
                        const b = cssMathEvalNodeWithCtx(ast, kids[1], ctx)?;
                        if (b <= 0.0 || b == 1.0) return err.DomainError;
                        return ln_x / std.math.log(f64, CSS_MATH_AST_E, b);
                    }
                    return ln_x;
                },
                .Exp => return std.math.exp(cssMathEvalNodeWithCtx(ast, kids[0], ctx)?),
            }
        },
    }
}

// ============================================================================
// 7. Canonical CSS Values 4/5 Serialization
// ============================================================================

fn serializeTerm(
    out: *OwnedBytes,
    n: CssMathNode,
    in_sum: bool,
    paren_frac_size: bool,
): void ! CssMathAstError {
    if (n.unit == .Size) {
        const c = cssMathAstCleanFloat(n.value);
        if (@abs(c - 1.0) < 1.0e-9) {
            out.appendSlice("size") catch return err.OutOfMemory;
            return;
        }
        const is_frac = @abs(c - @round(c)) > 1.0e-9;
        const wrap = in_sum || (paren_frac_size && is_frac);
        if (wrap) out.appendByte('(') catch return err.OutOfMemory;
        cssMathAstAppendCanonicalFloat(out, c)?;
        out.appendSlice(" * size") catch return err.OutOfMemory;
        if (wrap) out.appendByte(')') catch return err.OutOfMemory;
        return;
    }

    if (std.math.isNan(n.value) || std.math.isInf(n.value)) {
        cssMathAstAppendCanonicalFloat(out, n.value)?;
        if (n.unit != .Number) {
            out.appendSlice(" * 1") catch return err.OutOfMemory;
            out.appendSlice(n.unit.asStr()) catch return err.OutOfMemory;
        }
        return;
    }

    cssMathAstAppendCanonicalFloat(out, n.value)?;
    out.appendSlice(n.unit.asStr()) catch return err.OutOfMemory;
}

fn serializeExprInner(
    out: *OwnedBytes,
    ast: &CssMathAst,
    idx: u32,
    in_sum: bool,
    opts: CssMathSerializeOptions,
): void ! CssMathAstError {
    const n = ast.getNode(idx);
    switch (n.kind) {
        .Term => {
            serializeTerm(out, n, in_sum, opts.paren_frac_size)?;
        },
        .Negate => {
            const kids = ast.nodeChildren(n);
            out.appendSlice("(-1 * ") catch return err.OutOfMemory;
            serializeExprInner(out, ast, kids[0], false, opts)?;
            out.appendByte(')') catch return err.OutOfMemory;
        },
        .Sum => {
            const kids = ast.nodeChildren(n);
            if (in_sum) out.appendByte('(') catch return err.OutOfMemory;
            for (i of 0..kids.len) {
                const kn = ast.getNode(kids[i]);
                if (i == 0) {
                    serializeExprInner(out, ast, kids[i], true, opts)?;
                } else {
                    const is_neg_literal = kn.kind == .Term && kn.unit != .Size &&
                        !std.math.isNan(kn.value) && !std.math.isInf(kn.value) && cssMathAstCleanFloat(kn.value) < 0.0;
                    if (is_neg_literal) {
                        out.appendSlice(" - ") catch return err.OutOfMemory;
                        const pos_node = CssMathNode{
                            kind: .Term,
                            dim: kn.dim,
                            unit: kn.unit,
                            value: -cssMathAstCleanFloat(kn.value),
                        };
                        serializeTerm(out, pos_node, true, opts.paren_frac_size)?;
                    } else {
                        out.appendSlice(" + ") catch return err.OutOfMemory;
                        serializeExprInner(out, ast, kids[i], true, opts)?;
                    }
                }
            }
            if (in_sum) out.appendByte(')') catch return err.OutOfMemory;
        },
        .Product => {
            const kids = ast.nodeChildren(n);
            if (in_sum) out.appendByte('(') catch return err.OutOfMemory;
            for (i of 0..kids.len) {
                if (i > 0) out.appendSlice(" * ") catch return err.OutOfMemory;
                const kn = ast.getNode(kids[i]);
                const need_paren = kn.kind == .Sum || kn.kind == .Product || kn.kind == .Quotient;
                if (need_paren) out.appendByte('(') catch return err.OutOfMemory;
                serializeExprInner(out, ast, kids[i], false, opts)?;
                if (need_paren) out.appendByte(')') catch return err.OutOfMemory;
            }
            if (in_sum) out.appendByte(')') catch return err.OutOfMemory;
        },
        .Quotient => {
            const kids = ast.nodeChildren(n);
            if (in_sum) out.appendByte('(') catch return err.OutOfMemory;
            const ln = ast.getNode(kids[0]);
            const rn = ast.getNode(kids[1]);
            if (ln.kind == .Sum) out.appendByte('(') catch return err.OutOfMemory;
            serializeExprInner(out, ast, kids[0], false, opts)?;
            if (ln.kind == .Sum) out.appendByte(')') catch return err.OutOfMemory;
            out.appendSlice(" / ") catch return err.OutOfMemory;
            if (rn.kind == .Sum || rn.kind == .Product || rn.kind == .Quotient) {
                out.appendByte('(') catch return err.OutOfMemory;
            }
            serializeExprInner(out, ast, kids[1], false, opts)?;
            if (rn.kind == .Sum || rn.kind == .Product || rn.kind == .Quotient) {
                out.appendByte(')') catch return err.OutOfMemory;
            }
            if (in_sum) out.appendByte(')') catch return err.OutOfMemory;
        },
        .Func => {
            const kids = ast.nodeChildren(n);
            out.appendSlice(n.func_kind.asStr()) catch return err.OutOfMemory;
            out.appendByte('(') catch return err.OutOfMemory;
            if (n.func_kind == .Round && n.rounding != .Nearest) {
                out.appendSlice(n.rounding.asStr()) catch return err.OutOfMemory;
                out.appendSlice(", ") catch return err.OutOfMemory;
            }
            for (i of 0..kids.len) {
                if (i > 0) out.appendSlice(", ") catch return err.OutOfMemory;
                serializeExprInner(out, ast, kids[i], false, opts)?;
            }
            out.appendByte(')') catch return err.OutOfMemory;
        },
    }
}

pub fn cssMathSerializeRootNode(
    out: *OwnedBytes,
    ast: &CssMathAst,
    root_idx: u32,
    opts: CssMathSerializeOptions,
): void ! CssMathAstError {
    const n = ast.getNode(root_idx);
    const needs_calc_wrap = opts.wrap_calc && switch (n.kind) {
        .Term => std.math.isNan(n.value) || std.math.isInf(n.value),
        .Func => false,
        else => true,
    };
    if (needs_calc_wrap) {
        out.appendSlice("calc(") catch return err.OutOfMemory;
        serializeExprInner(out, ast, root_idx, false, opts)?;
        out.appendByte(')') catch return err.OutOfMemory;
    } else {
        serializeExprInner(out, ast, root_idx, false, opts)?;
    }
}

// ============================================================================
// 8. Top-Level `calc()` Parsing & CSS Values 4 Interpolation
// ============================================================================

/// 便捷解析 CSS 数学表达式为 Typed AST
pub fn parseCssMathAst(alloc: std.mem.Allocator, raw: []const u8): CssMathAst ! CssMathAstError {
    return CssMathAst.parse(alloc, raw);
}

/// 便捷解析并规范化化简 CSS 数学表达式为规范字符串
pub fn simplifyCssMathString(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes ! CssMathAstError {
    const ast = CssMathAst.parse(alloc, raw)?;
    return ast.serialize(alloc);
}

/// `calc()` 插值结果容器（含是否离散回退标志、结果 AST 与规范序列化字符串）
pub struct CssCalcInterpResult {
    pub discrete: bool,
    pub ast: CssMathAst,
    pub serialized: OwnedBytes,

    ~init() {
        _.ast.deinit();
        _.serialized.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

/// CSS Values 4 `calc()` AST 插值：构造 `(1 - p) * from + p * to` 并化简合并同类项
pub fn interpolateCalcExpr(
    alloc: std.mem.Allocator,
    from_ast: &CssMathAst,
    to_ast: &CssMathAst,
    p: f64,
): CssMathAst ! CssMathAstError {
    return interpolateCalcExprWithOptions(alloc, from_ast, to_ast, p, CssMathInterpOptions{});
}

/// 带选项的 CSS Values 4 `calc()` AST 插值（支持 `p < 0` / `p > 1` 弹性缓动与零项保留）
pub fn interpolateCalcExprWithOptions(
    alloc: std.mem.Allocator,
    from_ast: &CssMathAst,
    to_ast: &CssMathAst,
    p: f64,
    opts: CssMathInterpOptions,
): CssMathAst ! CssMathAstError {
    const f_dim = from_ast.rootDimension();
    const t_dim = to_ast.rootDimension();

    // 独立零值 `0` 允许适配对侧维度（如 `0` <-> `100px`）
    let eff_f_zero_coerce = false;
    let eff_t_zero_coerce = false;
    let res_dim: CssMathDimension = f_dim;
    if (d := f_dim.addResult(t_dim)) {
        res_dim = d;
    } else if (f_dim == .Number) {
        if (ft := from_ast.getSingleTerm()) {
            if (ft.unit == .Number && @abs(ft.value) < CSS_MATH_AST_EPS) {
                eff_f_zero_coerce = true;
                res_dim = t_dim;
            }
        }
        if (!eff_f_zero_coerce) return err.IncompatibleDimensions;
    } else if (t_dim == .Number) {
        if (tt := to_ast.getSingleTerm()) {
            if (tt.unit == .Number && @abs(tt.value) < CSS_MATH_AST_EPS) {
                eff_t_zero_coerce = true;
                res_dim = f_dim;
            }
        }
        if (!eff_t_zero_coerce) return err.IncompatibleDimensions;
    } else {
        return err.IncompatibleDimensions;
    }

    // 边界 p == 0 直接化简 `from` 端点，避免 `0 * infinity -> NaN` 并对齐 WPT `0%` at `p=0` => `0%`
    if (@abs(p) < CSS_MATH_AST_EPS && !eff_f_zero_coerce) {
        let s0 = from_ast.simplify(alloc, false)?;
        if (opts.clamp_non_negative) {
            if (st := s0.getSingleTerm()) {
                if (!std.math.isNan(st.value) && st.value < 0.0) {
                    s0.nodes.items[s0.root as usize].value = 0.0;
                }
            }
        }
        return s0;
    }
    if (!opts.preserve_zero_terms && @abs(p - 1.0) < CSS_MATH_AST_EPS && !eff_t_zero_coerce) {
        let s1 = to_ast.simplify(alloc, false)?;
        if (opts.clamp_non_negative) {
            if (st := s1.getSingleTerm()) {
                if (!std.math.isNan(st.value) && st.value < 0.0) {
                    s1.nodes.items[s1.root as usize].value = 0.0;
                }
            }
        }
        return s1;
    }

    let combined = CssMathAst.init(alloc);
    const q = 1.0 - p;

    let f_node: u32 = 0;
    if (eff_f_zero_coerce) {
        const zu = if (tt := to_ast.getSingleTerm()) tt.unit else defaultZeroUnitForDim(t_dim);
        f_node = combined.addTerm(0.0, zu)?;
    } else {
        const fc = cssMathCloneNodeInto(&combined, from_ast, from_ast.root)?;
        f_node = cssMathScaleNodeInPlace(&combined, fc, q, opts.preserve_zero_terms)?;
    }

    let t_node: u32 = 0;
    if (eff_t_zero_coerce) {
        const zu = if (ft := from_ast.getSingleTerm()) ft.unit else defaultZeroUnitForDim(f_dim);
        t_node = combined.addTerm(0.0, zu)?;
    } else {
        const tc = cssMathCloneNodeInto(&combined, to_ast, to_ast.root)?;
        t_node = cssMathScaleNodeInPlace(&combined, tc, p, opts.preserve_zero_terms)?;
    }

    const pair: [2]u32 = [f_node, t_node];
    const cstart = combined.addChildren(pair[0..])?;
    combined.root = combined.addNode(CssMathNode{
        kind: .Sum,
        dim: res_dim,
        child_start: cstart,
        child_len: 2,
    })?;

    let simplified = combined.simplify(alloc, opts.preserve_zero_terms)?;
    if (opts.clamp_non_negative) {
        if (st := simplified.getSingleTerm()) {
            if (!std.math.isNan(st.value) && st.value < 0.0) {
                simplified.nodes.items[simplified.root as usize].value = 0.0;
            }
        }
    }
    return simplified;
}

/// CSS Values 4 `calc()` 字符串插值（返回规范序列化字符串）
pub fn interpolateCalcString(
    alloc: std.mem.Allocator,
    from_raw: []const u8,
    to_raw: []const u8,
    p: f64,
): OwnedBytes ! CssMathAstError {
    const res = interpolateCalcStringWithOptions(alloc, from_raw, to_raw, p, CssMathInterpOptions{})?;
    if (res.discrete) return err.IncompatibleDimensions;
    let out = OwnedBytes.init(alloc);
    out.appendSlice(res.serialized.asSlice()) catch return err.OutOfMemory;
    return out;
}

/// 带完整选项的 `calc()` 字符串插值（不兼容维度时自动返回 `discrete: true` 及回退值）
pub fn interpolateCalcStringWithOptions(
    alloc: std.mem.Allocator,
    from_raw: []const u8,
    to_raw: []const u8,
    p: f64,
    opts: CssMathInterpOptions,
): CssCalcInterpResult ! CssMathAstError {
    const parse_opts = CssMathParseOptions{
        allow_size_keyword: false,
        resolve_em_px: opts.font_size_px,
    };
    const f_ast = CssMathAst.parseWithOptions(alloc, from_raw, parse_opts) catch {
        const chosen = if (p < 0.5) cssMathAstTrimWs(from_raw) else cssMathAstTrimWs(to_raw);
        let ser = OwnedBytes.fromSlice(alloc, chosen) catch return err.OutOfMemory;
        return CssCalcInterpResult{
            discrete: true,
            ast: CssMathAst.init(alloc),
            serialized: ser,
        };
    };
    const t_ast = CssMathAst.parseWithOptions(alloc, to_raw, parse_opts) catch {
        const chosen = if (p < 0.5) cssMathAstTrimWs(from_raw) else cssMathAstTrimWs(to_raw);
        let ser = OwnedBytes.fromSlice(alloc, chosen) catch return err.OutOfMemory;
        return CssCalcInterpResult{
            discrete: true,
            ast: CssMathAst.init(alloc),
            serialized: ser,
        };
    };
    const interp_ast = interpolateCalcExprWithOptions(alloc, &f_ast, &t_ast, p, opts) catch {
        const chosen = if (p < 0.5) cssMathAstTrimWs(from_raw) else cssMathAstTrimWs(to_raw);
        let ser = OwnedBytes.fromSlice(alloc, chosen) catch return err.OutOfMemory;
        return CssCalcInterpResult{
            discrete: true,
            ast: CssMathAst.init(alloc),
            serialized: ser,
        };
    };
    const ser = interp_ast.serializeWithOptions(alloc, CssMathSerializeOptions{
        wrap_calc: true,
        preserve_zero_terms: opts.preserve_zero_terms,
    })?;
    return CssCalcInterpResult{
        discrete: false,
        ast: interp_ast,
        serialized: ser,
    };
}

