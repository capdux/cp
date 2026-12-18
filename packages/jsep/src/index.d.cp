// Type definitions for CP

import { isDigit } from "cap:ascii";
import {  } from "./ast.cp";
import {  } from "./config.cp";
export class BiopInfo {
    value: &[]u8,
    prec: f64,
    right_a: bool,
}

export union(enum) StackItem {
    expr: &mut ast.Expr,
    op: BiopInfo,
}

export class Jsep {
    expr: &[]u8,
    index: usize,
    config: &cfg.JsepConfig,
    arena: std.mem.Allocator,
    error_info: ast.ParseErrorInfo?,
    fn init(arena: std.mem.Allocator, expr: &[]u8, config: &cfg.JsepConfig): Jsep;
    fn version(): &[]u8;
    fn toString(): &[]u8;
    fn code(): u8;
    fn codeAt(pos: usize): u8;
    fn fail(_: auto, err: ast.JsepError, message: &[]u8): ast.JsepError;
    fn runHook(_: auto, name: &[]u8, node: (&mut ast.Expr)?): (&mut ast.Expr)? ! ast.JsepError;
    fn searchHook(_: auto, name: &[]u8): (&mut ast.Expr)? ! ast.JsepError;
    fn gobbleSpaces(_: auto): void ! ast.JsepError;
    fn parse(_: auto): &mut ast.Expr ! ast.JsepError;
    fn gobbleExpressions(_: auto, until_code: u8?): []&mut ast.Expr ! ast.JsepError;
    fn gobbleExpression(_: auto): (&mut ast.Expr)? ! ast.JsepError;
    fn gobbleTernary(_: auto, test_node: &mut ast.Expr): &mut ast.Expr ! ast.JsepError;
    fn gobbleBinaryOp(_: auto): (&[]u8)? ! ast.JsepError;
    fn gobbleBinaryExpression(_: auto): (&mut ast.Expr)? ! ast.JsepError;
    fn gobbleToken(_: auto): (&mut ast.Expr)? ! ast.JsepError;
    fn gobbleTokenProperty(_: auto, start_node: &mut ast.Expr): &mut ast.Expr ! ast.JsepError;
    fn gobbleNumericLiteral(_: auto): &mut ast.Expr ! ast.JsepError;
    fn gobbleStringLiteral(_: auto): &mut ast.Expr ! ast.JsepError;
    fn gobbleIdentifier(_: auto): &mut ast.Expr ! ast.JsepError;
    fn gobbleArguments(_: auto, termination: u8): [](&mut ast.Expr)? ! ast.JsepError;
    fn gobbleGroup(_: auto): (&mut ast.Expr)? ! ast.JsepError;
    fn gobbleArray(_: auto): &mut ast.Expr ! ast.JsepError;
}

export fn parseWithConfig(alloc: std.mem.Allocator, expr: &[]u8, config: &cfg.JsepConfig): ast.ParseResult ! ast.JsepError;
export fn parse(alloc: std.mem.Allocator, expr: &[]u8): ast.ParseResult ! ast.JsepError;
