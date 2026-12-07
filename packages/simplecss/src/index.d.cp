// Type definitions for CP

import { isDigit, isHexDigit } from "cap:ascii";
import { TextPos, InvalidByteInfo, CssError, ByteResult, SliceResult, UnitResult, Stream, trimCssStr } from "./stream.cp";
import { AttributeOperator, PseudoClass, AttributeSelectorData, SimpleSelectorType, SubSelector, SimpleSelector, Combinator, Component, Selector, ParseSelectorResult, SelectorToken, SelectorTokenResult, SelectorTokenizer, parseSelectorWithOffset } from "./selector.cp";
export class Declaration {
    name: &[]u8,
    value: &[]u8,
    important: bool,
    fn eql(other: Declaration): bool;
}

export class Rule {
    selector: Selector,
    declarations: std.ArrayList(Declaration),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Rule;
}

export class StyleSheet {
    allocator: std.mem.Allocator,
    rules: std.ArrayList(Rule),
    fn init(allocator: std.mem.Allocator): StyleSheet;
    fn deinit(_: auto);
    fn parse(allocator: std.mem.Allocator, text: &[]u8): StyleSheet;
    fn parseMore(_: auto, text: &[]u8);
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export fn specificityGreater(a: [3]u8, b: [3]u8): bool;
export fn consumeStatement(allocator: std.mem.Allocator, s: &mut Stream, rules: &mut std.ArrayList(Rule)): UnitResult;
export fn consumeAtRule(s: &mut Stream): UnitResult;
export fn consumeRuleSet(allocator: std.mem.Allocator, s: &mut Stream, rules: &mut std.ArrayList(Rule)): UnitResult;
export fn consumeBlock(s: &mut Stream);
export fn consumeUntilBlockEnd(s: &mut Stream);
export fn consumeDeclarations(allocator: std.mem.Allocator, s: &mut Stream): std.ArrayList(Declaration);
export class DeclarationTokenizer {
    stream: Stream,
    fn from(text: &[]u8): DeclarationTokenizer;
    fn next(_: auto): Declaration?;
}

export fn consumeDeclaration(s: &mut Stream): DeclarationResult;
export fn consumeDigits(s: &mut Stream);
export fn consumeTerm(s: &mut Stream): UnitResult;
