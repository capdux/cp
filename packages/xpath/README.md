[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# xpath

> Version: `0.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

DOM 3 XPath 1.0 implementation and helper in pure CP with full lexer, AST parser, 13 axes, 27 core functions, namespaces, and XPathResult

## Install & Import

```bash
cap add xpath
```

```cp
import { evalExpr } from "xpath";
```

## Core Exported API

- `export class EvaluateOptions`
- `export class XPathResult`
- `export class EvalEnv`
- `export class CompiledXPath`
- `export class NamespacedSelector`
- `export class XPathEvaluator`
- `export fn evalExpr(env: &EvalEnv, expr_id: ExprId, ctx_node: NodeId, pos: usize, size: usize): XPathValue ! XPathError;`
- `export fn evalBinary(env: &EvalEnv, op: BinaryOp, lhs_id: ExprId, rhs_id: ExprId, ctx_node: NodeId, pos: usize, size: usize): XPathValue ! XPathError;`
- `export fn evalStepOnSet(env: &EvalEnv, input: &NodeSet, step: &Step): NodeSet ! XPathError;`
- `export fn applyPredicate(env: &EvalEnv, nodes: &NodeSet, pred_expr: ExprId, reverse: bool): NodeSet ! XPathError;`
- `export fn parse(alloc: std.mem.Allocator, expression: &[]u8): CompiledXPath ! XPathError;`
- `export fn evaluate(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId, namespaces: &[]NamespaceBinding, result_type: u16): XPathResult ! XPathError;`
- `export fn select(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId): XPathValue ! XPathError;`
- `export fn selectWithResolver(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId, namespaces: &[]NamespaceBinding): XPathValue ! XPathError;`
- `export fn select1(alloc: std.mem.Allocator, expression: &[]u8, doc: &DomDocument, context_node: NodeId): NodeId? ! XPathError;`
- `export fn useNamespaces(bindings: &[]NamespaceBinding): NamespacedSelector;`
