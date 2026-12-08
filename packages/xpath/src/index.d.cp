// Type definitions for CP

import { NodeId, XPathError, XPathResultType, NamespaceBinding, DomDocument } from "./types.cp";
import { ValueKind, NodeSet, XPathValue, CompareOp, compareXPathValues } from "./nodeset.cp";
import { ExprId, BinaryOp, ExprKind, Step, ExprArena, isReverseAxis } from "./ast.cp";
import { parseExpression } from "./parser.cp";
import { NamespaceResolver, matchesNodeTest, collectAxis } from "./axes.cp";
import { VariableBinding, FunctionContext, CustomFunctionBinding, callFunction } from "./functions.cp";
export class EvaluateOptions {
    namespaces: &[]NamespaceBinding,
    variables: &[]VariableBinding,
    functions: &[]CustomFunctionBinding,
    position: usize,
    size: usize,
    allow_any_namespace_for_no_prefix: bool,
    is_html: bool,
}

export class XPathResult {
    alloc: std.mem.Allocator,
    result_type: u16,
    number_value: f64,
    string_value: []u8,
    boolean_value: bool,
    nodes: std.ArrayList(NodeId),
    iter_index: usize,
    invalid_iterator_state: bool,
    fn deinit(_: auto);
    fn singleNodeValue(): NodeId?;
    fn snapshotLength(): usize;
    fn snapshotItem(index: usize): NodeId?;
    fn iterateNext(_: auto): NodeId?;
}

export class EvalEnv {
    alloc: std.mem.Allocator,
    doc: &DomDocument,
    arena: &ExprArena,
    ns_resolver: NamespaceResolver,
    variables: &[]VariableBinding,
    functions: &[]CustomFunctionBinding,
}

export fn evalExpr(env: &EvalEnv, expr_id: ExprId, ctx_node: NodeId, pos: usize, size: usize): XPathValue ! XPathError;
export fn evalBinary(env: &EvalEnv, op: BinaryOp, lhs_id: ExprId, rhs_id: ExprId, ctx_node: NodeId, pos: usize, size: usize): XPathValue ! XPathError;
export fn evalStepOnSet(env: &EvalEnv, input: &NodeSet, step: &Step): NodeSet ! XPathError;
export fn applyPredicate(env: &EvalEnv, nodes: &NodeSet, pred_expr: ExprId, reverse: bool): NodeSet ! XPathError;
export class CompiledXPath {
    alloc: std.mem.Allocator,
    arena: ExprArena,
    fn parse(alloc: std.mem.Allocator, expression: &[]u8): CompiledXPath ! XPathError;
    fn deinit(_: auto);
    fn evaluateValue(doc: &DomDocument, context_node: NodeId, opts: EvaluateOptions): XPathValue ! XPathError;
    fn evaluateBoolean(doc: &DomDocument, context_node: NodeId, opts: EvaluateOptions): bool ! XPathError;
    fn evaluateNumber(doc: &DomDocument, context_node: NodeId, opts: EvaluateOptions): f64 ! XPathError;
    fn evaluateString(doc: &DomDocument, context_node: NodeId, opts: EvaluateOptions): []u8 ! XPathError;
    fn evaluateNodeSet(doc: &DomDocument, context_node: NodeId, opts: EvaluateOptions): NodeSet ! XPathError;
    fn selectNodes(doc: &DomDocument, context_node: NodeId, opts: EvaluateOptions): []NodeId ! XPathError;
    fn select1Node(doc: &DomDocument, context_node: NodeId, opts: EvaluateOptions): NodeId? ! XPathError;
}

export fn parse(alloc: std.mem.Allocator, expression: &[]u8): CompiledXPath ! XPathError;
export fn evaluate(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId, namespaces: &[]NamespaceBinding, result_type: u16): XPathResult ! XPathError;
export fn select(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId): XPathValue ! XPathError;
export fn selectWithResolver(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId, namespaces: &[]NamespaceBinding): XPathValue ! XPathError;
export fn select1(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId): NodeId? ! XPathError;
export class NamespacedSelector {
    bindings: &[]NamespaceBinding,
    fn init(bindings: &[]NamespaceBinding): NamespacedSelector;
    fn select(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId): XPathValue ! XPathError;
    fn select1(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId): NodeId? ! XPathError;
}

export fn useNamespaces(bindings: &[]NamespaceBinding): NamespacedSelector;
export class XPathEvaluator {
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): XPathEvaluator;
    fn createExpression(expression: &[]u8): CompiledXPath ! XPathError;
    fn evaluate(expression: &[]u8, doc: &DomDocument, context_node: NodeId, namespaces: &[]NamespaceBinding, result_type: u16): XPathResult ! XPathError;
}

