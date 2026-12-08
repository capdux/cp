// Type definitions for CP

import { isAlpha, isAlnum, isSpace, strEq, startsWith } from "cap:ascii";
export enum NameMatcherKind {
    Exact,
    Prefix,
    Contains,
    Suffix
}

export class NameMatcher {
    kind: NameMatcherKind,
    pattern: string,
    fn exact(name: string): NameMatcher;
    fn prefix(pat: string): NameMatcher;
    fn contains(pat: string): NameMatcher;
    fn suffix(pat: string): NameMatcher;
    fn matches(name: string): bool;
}

export fn checkName(name: string, matchers: &[]NameMatcher): bool;
export enum TokenKind {
    Ident,
    Punct,
    Other
}

export class Token {
    kind: TokenKind,
    start: usize,
    end: usize,
    text: string,
}

export fn isIdentStart(c: u8): bool;
export fn isIdentPart(c: u8): bool;
export fn tokenizeJs(alloc: std.mem.Allocator, code: string): !std.ArrayListUnmanaged(Token);
export class FunctionSpan {
    kw_idx: usize,
    name: string,
    body_start: usize,
    body_end: usize,
    already_async: bool,
    make_async: bool,
}

export fn findMatchingPair(tokens: &[]Token, open_idx: usize, open_ch: string, close_ch: string): usize;
export class CalleeInfo {
    name: string,
    start_pos: usize,
}

export fn extractCalleeName(tokens: &[]Token, call_paren_idx: usize, buf: []u8): CalleeInfo?;
export fn isPrecededByAwait(tokens: &[]Token, call_paren_idx: usize): bool;
export fn isFunctionHeader(tokens: &[]Token, call_paren_idx: usize): bool;
export class InsertEdit {
    pos: usize,
    text: string,
}

export fn degenerator(alloc: std.mem.Allocator, code: string, initial_names: &[]NameMatcher): ![]u8;
export fn degeneratorStrings(alloc: std.mem.Allocator, code: string, names: &[]string): ![]u8;
export class CompileOptions {
    filename: string,
    names: &[]NameMatcher,
    sandbox_names: &[]string,
}

export class CompiledFunction {
    compiled: []u8,
    return_name: string,
    filename: string,
    sandbox_keys: [][]u8,
    fn toString(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn compile(alloc: std.mem.Allocator, code: string, return_name: string, opts: CompileOptions): !CompiledFunction;
