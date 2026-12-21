// Source: npm/xpath@0.1.0 (https://github.com/goto100/xpath, MIT) | Upstream LOC: 5208 -> CP LOC: 4194 (80.5%)
// Pure CP migration of goto100/xpath@0.1.0 — DOM 3 XPath 1.0 engine & helper library.
// Reuses cap:xml (`XmlParser`) for XML 1.0 DOM parsing.

const std = @import("std");

export {
    NodeId,
    NULL_NODE,
    XPathError,
    XPathExceptionCode,
    XPathResultType,
    DomNodeType,
    NamespaceBinding,
    DomNode,
    DomDocument,
    isElement,
    isAttribute,
    isTextNode,
    isCDATASection,
    isProcessingInstruction,
    isComment,
    isDocumentNode,
    isDocumentTypeNode,
    isDocumentFragment,
} from "./types.cp";

export {
    ValueKind,
    NodeSet,
    XPathValue,
    CompareOp,
    parseXPathNumber,
    formatXPathNumber,
    compareXPathValues,
} from "./nodeset.cp";

export {
    TokenKind,
    Token,
    Lexer,
} from "./lexer.cp";

export {
    ExprId,
    NULL_EXPR,
    Axis,
    axisFromName,
    axisName,
    isReverseAxis,
    NodeTestKind,
    NodeTest,
    Step,
    BinaryOp,
    ExprKind,
    Expr,
    ExprArena,
} from "./ast.cp";

export {
    Parser,
    parseExpression,
} from "./parser.cp";

export {
    NamespaceResolver,
    principalNodeType,
    matchesNodeTest,
    collectAxis,
} from "./axes.cp";

export {
    VariableBinding,
    FunctionContext,
    CustomFunctionFn,
    CustomFunctionBinding,
    callFunction,
} from "./functions.cp";

export {
    DocumentPosition,
    XPathException,
    DomNSResolver,
    createNSResolver,
    isAncestorOf,
    getNodeDepth,
    compareDocumentPosition,
    getAncestors,
    firstChild,
    lastChild,
    previousSibling,
    nextSibling,
    getElementsByTagName,
    getElementsByTagNameNS,
    getPathToNode,
    serializeNode,
} from "./dom_helpers.cp";

export {
    ExprStats,
    analyzeExpression,
    validateCoreFunctionArity,
    isCoreFunctionName,
    validateExpression,
    foldConstants,
    extractVariables,
    extractPrefixes,
    XPathCache,
} from "./extensions.cp";

import {
    NodeId,
    XPathError,
    XPathResultType,
    NamespaceBinding,
    DomDocument,
} from "./types.cp";
import {
    ValueKind,
    NodeSet,
    XPathValue,
    CompareOp,
    compareXPathValues,
} from "./nodeset.cp";
import {
    ExprId,
    BinaryOp,
    ExprKind,
    Step,
    ExprArena,
    isReverseAxis,
} from "./ast.cp";
import { parseExpression } from "./parser.cp";
import { NamespaceResolver, matchesNodeTest, collectAxis } from "./axes.cp";
import { VariableBinding, FunctionContext, CustomFunctionBinding, callFunction } from "./functions.cp";

pub struct EvaluateOptions {
    namespaces: []const NamespaceBinding = &.{},
    variables: []const VariableBinding = &.{},
    functions: []const CustomFunctionBinding = &.{},
    position: usize = 1,
    size: usize = 1,
    allow_any_namespace_for_no_prefix: bool = false,
    is_html: bool = false,
}

/// DOM Level 3 `XPathResult` wrapper with iterator and snapshot accessors.
pub struct XPathResult {
    alloc: std.mem.Allocator,
    result_type: u16,
    number_value: f64 = 0.0,
    string_value: []u8 = &.{},
    boolean_value: bool = false,
    nodes: std.ArrayList(NodeId) = std.ArrayList(NodeId).empty,
    iter_index: usize = 0,
    invalid_iterator_state: bool = false,

    pub fn deinit(*_) {
        if (_.string_value.len > 0) {
            unsafe { _.alloc.free(_.string_value); }
            _.string_value = &.{};
        }
        _.nodes.deinit(_.alloc);
    }

    pub fn singleNodeValue(): NodeId? {
        if (_.nodes.items.len == 0) return null;
        return _.nodes.items[0];
    }

    pub fn snapshotLength(): usize {
        return _.nodes.items.len;
    }

    pub fn snapshotItem(index: usize): NodeId? {
        if (index >= _.nodes.items.len) return null;
        return _.nodes.items[index];
    }

    pub fn iterateNext(*_): NodeId? {
        if (_.iter_index >= _.nodes.items.len) return null;
        const id = _.nodes.items[_.iter_index];
        _.iter_index += 1;
        return id;
    }
}

struct EvalEnv {
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    arena: *const ExprArena,
    ns_resolver: NamespaceResolver,
    variables: []const VariableBinding,
    functions: []const CustomFunctionBinding,
}

fn evalExpr(env: *const EvalEnv, expr_id: ExprId, ctx_node: NodeId, pos: usize, size: usize): XPathValue ! XPathError {
    const e = env.arena.get(expr_id);

    if (e.kind == ExprKind.Literal) {
        return XPathValue.fromString(env.alloc, e.text);
    }
    if (e.kind == ExprKind.Number) {
        return XPathValue.fromNumber(e.num);
    }
    if (e.kind == ExprKind.VarRef) {
        let i: usize = 0;
        while (i < env.variables.len) {
            if (std.mem.eql(u8, env.variables[i].name, e.text)) {
                return env.variables[i].value.clone(env.alloc);
            }
            i += 1;
        }
        return XPathError.UnknownVariable;
    }
    if (e.kind == ExprKind.UnaryNeg) {
        let inner = try evalExpr(env, e.lhs, ctx_node, pos, size);
        defer inner.deinit(env.alloc);
        const n = try inner.toNumber(env.alloc, env.doc);
        return XPathValue.fromNumber(-n);
    }
    if (e.kind == ExprKind.Binary) {
        return evalBinary(env, e.bin_op, e.lhs, e.rhs, ctx_node, pos, size);
    }
    if (e.kind == ExprKind.FunctionCall) {
        let eval_args = unsafe { env.alloc.alloc(XPathValue, e.args.items.len) } catch return XPathError.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) { eval_args[k].deinit(env.alloc); k += 1; }
            unsafe { env.alloc.free(eval_args); }
        }
        while (built < e.args.items.len) {
            eval_args[built] = try evalExpr(env, e.args.items[built], ctx_node, pos, size);
            built += 1;
        }
        defer {
            let k: usize = 0;
            while (k < eval_args.len) { eval_args[k].deinit(env.alloc); k += 1; }
            unsafe { env.alloc.free(eval_args); }
        }
        const fctx = FunctionContext{
            .alloc = env.alloc,
            .doc = env.doc,
            .context_node = ctx_node,
            .position = pos,
            .size = size,
        };
        return callFunction(fctx, e.text, eval_args, env.functions);
    }
    if (e.kind == ExprKind.LocationPath) {
        let current = if (e.is_absolute)
            try NodeSet.fromSingle(env.alloc, env.doc.root_id)
        else
            try NodeSet.fromSingle(env.alloc, ctx_node);
        errdefer current.deinit();

        let s: usize = 0;
        while (s < e.steps.items.len) {
            const next_set = try evalStepOnSet(env, &current, &e.steps.items[s]);
            current.deinit();
            current = next_set;
            s += 1;
        }
        current.sortAndDedup(env.doc);
        return XPathValue.fromNodeSet(current);
    }
    if (e.kind == ExprKind.FilterExpr) {
        let base = try evalExpr(env, e.lhs, ctx_node, pos, size);
        errdefer base.deinit(env.alloc);
        if (base.kind != ValueKind.NodeSet) return XPathError.TypeMismatch;
        let current = base.nodeset.?;
        base.nodeset = null;
        errdefer current.deinit();
        current.sortAndDedup(env.doc);

        let p: usize = 0;
        while (p < e.args.items.len) {
            const filtered = try applyPredicate(env, &current, e.args.items[p], false);
            current.deinit();
            current = filtered;
            p += 1;
        }
        return XPathValue.fromNodeSet(current);
    }
    if (e.kind == ExprKind.PathExpr) {
        let left_val = try evalExpr(env, e.lhs, ctx_node, pos, size);
        defer left_val.deinit(env.alloc);
        if (left_val.kind != ValueKind.NodeSet) return XPathError.TypeMismatch;
        const lns = left_val.nodeset.?;
        const rhs_expr = env.arena.get(e.rhs);
        let result = NodeSet.init(env.alloc);
        errdefer result.deinit();

        let i: usize = 0;
        while (i < lns.nodes.items.len) {
            let cur_set = try NodeSet.fromSingle(env.alloc, lns.nodes.items[i]);
            let s: usize = 0;
            while (s < rhs_expr.steps.items.len) {
                const next_set = try evalStepOnSet(env, &cur_set, &rhs_expr.steps.items[s]);
                cur_set.deinit();
                cur_set = next_set;
                s += 1;
            }
            try result.mergeFrom(&cur_set);
            cur_set.deinit();
            i += 1;
        }
        result.sortAndDedup(env.doc);
        return XPathValue.fromNodeSet(result);
    }
    return XPathError.InvalidExpression;
}

fn evalBinary(
    env: *const EvalEnv,
    op: BinaryOp,
    lhs_id: ExprId,
    rhs_id: ExprId,
    ctx_node: NodeId,
    pos: usize,
    size: usize,
): XPathValue ! XPathError {
    // Short-circuit boolean operators
    if (op == BinaryOp.Or) {
        let lv = try evalExpr(env, lhs_id, ctx_node, pos, size);
        const lb = lv.toBoolean();
        lv.deinit(env.alloc);
        if (lb) return XPathValue.fromBoolean(true);
        let rv = try evalExpr(env, rhs_id, ctx_node, pos, size);
        const rb = rv.toBoolean();
        rv.deinit(env.alloc);
        return XPathValue.fromBoolean(rb);
    }
    if (op == BinaryOp.And) {
        let lv = try evalExpr(env, lhs_id, ctx_node, pos, size);
        const lb = lv.toBoolean();
        lv.deinit(env.alloc);
        if (!lb) return XPathValue.fromBoolean(false);
        let rv = try evalExpr(env, rhs_id, ctx_node, pos, size);
        const rb = rv.toBoolean();
        rv.deinit(env.alloc);
        return XPathValue.fromBoolean(rb);
    }

    let lv = try evalExpr(env, lhs_id, ctx_node, pos, size);
    defer lv.deinit(env.alloc);
    let rv = try evalExpr(env, rhs_id, ctx_node, pos, size);
    defer rv.deinit(env.alloc);

    if (op == BinaryOp.Union) {
        if (lv.kind != ValueKind.NodeSet or rv.kind != ValueKind.NodeSet) return XPathError.TypeMismatch;
        let out = try lv.nodeset.?.clone(env.alloc);
        errdefer out.deinit();
        try out.mergeFrom(&rv.nodeset.?);
        out.sortAndDedup(env.doc);
        return XPathValue.fromNodeSet(out);
    }

    if (op == BinaryOp.Eq or op == BinaryOp.Neq or op == BinaryOp.Lt or
        op == BinaryOp.Lte or op == BinaryOp.Gt or op == BinaryOp.Gte)
    {
        const cop = if (op == BinaryOp.Eq) CompareOp.Eq
            else if (op == BinaryOp.Neq) CompareOp.Neq
            else if (op == BinaryOp.Lt) CompareOp.Lt
            else if (op == BinaryOp.Lte) CompareOp.Lte
            else if (op == BinaryOp.Gt) CompareOp.Gt
            else CompareOp.Gte;
        return XPathValue.fromBoolean(try compareXPathValues(env.alloc, env.doc, &lv, &rv, cop));
    }

    const ln = try lv.toNumber(env.alloc, env.doc);
    const rn = try rv.toNumber(env.alloc, env.doc);
    if (op == BinaryOp.Add) return XPathValue.fromNumber(ln + rn);
    if (op == BinaryOp.Sub) return XPathValue.fromNumber(ln - rn);
    if (op == BinaryOp.Mul) return XPathValue.fromNumber(ln * rn);
    if (op == BinaryOp.Div) return XPathValue.fromNumber(ln / rn);
    return XPathValue.fromNumber(@rem(ln, rn));
}

fn evalStepOnSet(env: *const EvalEnv, input: *const NodeSet, step: *const Step): NodeSet ! XPathError {
    let result = NodeSet.init(env.alloc);
    errdefer result.deinit();

    const reverse = isReverseAxis(step.axis);
    let i: usize = 0;
    while (i < input.nodes.items.len) {
        let axis_nodes = NodeSet.init(env.alloc);
        defer axis_nodes.deinit();
        try collectAxis(env.doc, input.nodes.items[i], step.axis, &axis_nodes);

        let matched = NodeSet.init(env.alloc);
        let j: usize = 0;
        while (j < axis_nodes.nodes.items.len) {
            const cid = axis_nodes.nodes.items[j];
            if (try matchesNodeTest(env.doc.getNode(cid), step.axis, step.test_spec, env.ns_resolver)) {
                try matched.push(cid);
            }
            j += 1;
        }

        let p: usize = 0;
        while (p < step.predicates.items.len) {
            const filtered = try applyPredicate(env, &matched, step.predicates.items[p], reverse);
            matched.deinit();
            matched = filtered;
            p += 1;
        }

        try result.mergeFrom(&matched);
        matched.deinit();
        i += 1;
    }

    result.sortAndDedup(env.doc);
    return result;
}

fn applyPredicate(env: *const EvalEnv, nodes: *const NodeSet, pred_expr: ExprId, reverse: bool): NodeSet ! XPathError {
    * = reverse;
    let out = NodeSet.init(env.alloc);
    errdefer out.deinit();
    const total = nodes.nodes.items.len;
    let i: usize = 0;
    while (i < total) {
        const nid = nodes.nodes.items[i];
        const position = i + 1;
        let val = try evalExpr(env, pred_expr, nid, position, total);
        defer val.deinit(env.alloc);
        const keep = if (val.kind == ValueKind.Number)
            (val.num == @as(f64, @floatFromInt(position)))
        else
            val.toBoolean();
        if (keep) try out.push(nid);
        i += 1;
    }
    return out;
}

/// Pre-compiled XPath expression matching `xpath.parse(expr)` (`XPathEvaluator`).
pub struct CompiledXPath {
    alloc: std.mem.Allocator,
    arena: ExprArena,

    pub static fn parse(alloc: std.mem.Allocator, expression: []const u8): CompiledXPath ! XPathError {
        const arena = try parseExpression(alloc, expression);
        return CompiledXPath{ .alloc = alloc, .arena = arena };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn evaluateValue(doc: *const DomDocument, context_node: NodeId, opts: EvaluateOptions): XPathValue ! XPathError {
        const env = EvalEnv{
            .alloc = _.alloc,
            .doc = doc,
            .arena = &_.arena,
            .ns_resolver = NamespaceResolver{
                .bindings = opts.namespaces,
                .allow_any_namespace_for_no_prefix = opts.allow_any_namespace_for_no_prefix,
                .is_html = opts.is_html or doc.is_html,
            },
            .variables = opts.variables,
            .functions = opts.functions,
        };
        return evalExpr(&env, _.arena.root, context_node, opts.position, opts.size);
    }

    pub fn evaluateBoolean(doc: *const DomDocument, context_node: NodeId, opts: EvaluateOptions): bool ! XPathError {
        let v = try _.evaluateValue(doc, context_node, opts);
        defer v.deinit(_.alloc);
        return v.toBoolean();
    }

    pub fn evaluateNumber(doc: *const DomDocument, context_node: NodeId, opts: EvaluateOptions): f64 ! XPathError {
        let v = try _.evaluateValue(doc, context_node, opts);
        defer v.deinit(_.alloc);
        return v.toNumber(_.alloc, doc);
    }

    pub fn evaluateString(doc: *const DomDocument, context_node: NodeId, opts: EvaluateOptions): ([]u8) ! XPathError {
        let v = try _.evaluateValue(doc, context_node, opts);
        defer v.deinit(_.alloc);
        return v.toString(_.alloc, doc);
    }

    pub fn evaluateNodeSet(doc: *const DomDocument, context_node: NodeId, opts: EvaluateOptions): NodeSet ! XPathError {
        let v = try _.evaluateValue(doc, context_node, opts);
        errdefer v.deinit(_.alloc);
        if (v.kind != ValueKind.NodeSet) return XPathError.TypeMismatch;
        const ns = v.nodeset.?;
        v.nodeset = null;
        return ns;
    }

    pub fn selectNodes(doc: *const DomDocument, context_node: NodeId, opts: EvaluateOptions): ([]NodeId) ! XPathError {
        let ns = try _.evaluateNodeSet(doc, context_node, opts);
        defer ns.deinit();
        return unsafe { _.alloc.dupe(NodeId, ns.toArray()) } catch return XPathError.OutOfMemory;
    }

    pub fn select1Node(doc: *const DomDocument, context_node: NodeId, opts: EvaluateOptions): NodeId? ! XPathError {
        let ns = try _.evaluateNodeSet(doc, context_node, opts);
        defer ns.deinit();
        return ns.first();
    }
}

/// Parses an XPath 1.0 expression string into a reusable `CompiledXPath` evaluator.
pub fn parse(alloc: std.mem.Allocator, expression: []const u8): CompiledXPath ! XPathError {
    return CompiledXPath.parse(alloc, expression);
}

/// DOM Level 3 `xpath.evaluate(expression, contextNode, resolver, resultType)`.
pub fn evaluateXPath(
    alloc: std.mem.Allocator,
    expression: []const u8,
    doc: *const DomDocument,
    context_node: NodeId,
    namespaces: []const NamespaceBinding,
    result_type: u16,
): XPathResult ! XPathError {
    let compiled = try CompiledXPath.parse(alloc, expression);
    defer compiled.deinit();

    let val = try compiled.evaluateValue(doc, context_node, EvaluateOptions{ .namespaces = namespaces });
    defer val.deinit(alloc);

    let rtype = result_type;
    if (rtype == XPathResultType.ANY_TYPE) {
        if (val.kind == ValueKind.Number) rtype = XPathResultType.NUMBER_TYPE
        else if (val.kind == ValueKind.String) rtype = XPathResultType.STRING_TYPE
        else if (val.kind == ValueKind.Boolean) rtype = XPathResultType.BOOLEAN_TYPE
        else rtype = XPathResultType.UNORDERED_NODE_ITERATOR_TYPE;
    }

    let res = XPathResult{ .alloc = alloc, .result_type = rtype };
    errdefer res.deinit();

    if (rtype == XPathResultType.NUMBER_TYPE) {
        res.number_value = try val.toNumber(alloc, doc);
    } else if (rtype == XPathResultType.STRING_TYPE) {
        res.string_value = try val.toString(alloc, doc);
    } else if (rtype == XPathResultType.BOOLEAN_TYPE) {
        res.boolean_value = val.toBoolean();
    } else {
        if (val.kind != ValueKind.NodeSet) return XPathError.TypeMismatch;
        res.nodes.appendSlice(alloc, val.nodeset.?.toArray()) catch return XPathError.OutOfMemory;
    }
    return res;
}

/// DOM Level 3 `xpath.evaluate(expression, contextNode, resolver, resultType)`.
pub fn evaluate(
    alloc: std.mem.Allocator,
    expression: []const u8,
    doc: *const DomDocument,
    context_node: NodeId,
    namespaces: []const NamespaceBinding,
    result_type: u16,
): XPathResult ! XPathError {
    return evaluateXPath(alloc, expression, doc, context_node, namespaces, result_type);
}

/// Convenience helper matching `xpath.select(expression, node)` returning an `XPathValue`.
pub fn select(alloc: std.mem.Allocator, expression: []const u8, doc: *const DomDocument, context_node: NodeId): XPathValue ! XPathError {
    return selectWithResolver(alloc, expression, doc, context_node, &.{});
}

/// Convenience helper matching `xpath.selectWithResolver(expression, node, resolver)`.
pub fn selectWithResolver(
    alloc: std.mem.Allocator,
    expression: []const u8,
    doc: *const DomDocument,
    context_node: NodeId,
    namespaces: []const NamespaceBinding,
): XPathValue ! XPathError {
    let compiled = try CompiledXPath.parse(alloc, expression);
    defer compiled.deinit();
    return compiled.evaluateValue(doc, context_node, EvaluateOptions{ .namespaces = namespaces });
}

/// Convenience helper matching `xpath.select1(expression, node)`.
pub fn select1(alloc: std.mem.Allocator, expression: []const u8, doc: *const DomDocument, context_node: NodeId): NodeId? ! XPathError {
    let compiled = try CompiledXPath.parse(alloc, expression);
    defer compiled.deinit();
    return compiled.select1Node(doc, context_node, EvaluateOptions{});
}

/// Bound namespace selector matching `xpath.useNamespaces(namespaceMap)`.
pub struct NamespacedSelector {
    bindings: []const NamespaceBinding,

    pub static fn init(bindings: []const NamespaceBinding): NamespacedSelector {
        return NamespacedSelector{ .bindings = bindings };
    }

    pub fn select(alloc: std.mem.Allocator, expression: []const u8, doc: *const DomDocument, context_node: NodeId): XPathValue ! XPathError {
        return selectWithResolver(alloc, expression, doc, context_node, _.bindings);
    }

    pub fn select1(alloc: std.mem.Allocator, expression: []const u8, doc: *const DomDocument, context_node: NodeId): NodeId? ! XPathError {
        let compiled = try CompiledXPath.parse(alloc, expression);
        defer compiled.deinit();
        return compiled.select1Node(doc, context_node, EvaluateOptions{ .namespaces = _.bindings });
    }
}

pub fn useNamespaces(bindings: []const NamespaceBinding): NamespacedSelector {
    return NamespacedSelector.init(bindings);
}

/// DOM Level 3 `XPathEvaluator` facade combining `createExpression`, `createNSResolver`, and `evaluate`.
pub struct XPathEvaluator {
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): XPathEvaluator {
        return XPathEvaluator{ .alloc = alloc };
    }

    pub fn createExpression(expression: []const u8): CompiledXPath ! XPathError {
        return CompiledXPath.parse(_.alloc, expression);
    }

    pub fn evaluate(
        expression: []const u8,
        doc: *const DomDocument,
        context_node: NodeId,
        namespaces: []const NamespaceBinding,
        result_type: u16,
    ): XPathResult ! XPathError {
        return evaluateXPath(_.alloc, expression, doc, context_node, namespaces, result_type);
    }
}
