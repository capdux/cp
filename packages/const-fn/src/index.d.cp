// Type definitions for CP

export class VersionReq {
    major: u32,
    minor: u32,
    fn init(major: u32, minor: u32): VersionReq;
    fn parse(s: &[]u8): !VersionReq;
    fn eql(other: VersionReq): bool;
}

export class CompilerVersion {
    minor: u32,
    nightly: bool,
    assume_incomplete_release: bool,
    fn stable(minor: u32): CompilerVersion;
    fn nightlyBuild(minor: u32): CompilerVersion;
    fn withIncompleteRelease(flag: bool): CompilerVersion;
    fn satisfies(req: VersionReq): bool;
}

export enum ArgKind {
    Always,
    Nightly,
    Version,
    Cfg,
    Feature
}

export class ConstFnArg {
    kind: ArgKind,
    version: VersionReq,
    expr: &[]u8,
    fn always(): ConstFnArg;
    fn nightly(): ConstFnArg;
    fn fromVersion(req: VersionReq): ConstFnArg;
    fn fromCfg(cfg_expr: &[]u8): ConstFnArg;
    fn fromFeature(feat_name: &[]u8): ConstFnArg;
}

export fn parseArg(raw_args: &[]u8): !ConstFnArg;
export class ParsedFunc {
    prefix: &[]u8,
    has_const: bool,
    suffix: &[]u8,
    fn parse(src: &[]u8): !ParsedFunc;
    fn render(allocator: std.mem.Allocator, print_const: bool): ![]u8;
}

export fn expand(allocator: std.mem.Allocator, raw_args: &[]u8, func_src: &[]u8, compiler: CompilerVersion): ![]u8;
export fn expandCfgPair(allocator: std.mem.Allocator, cfg_expr: &[]u8, func: ParsedFunc): ![]u8;
export fn formatCompileError(allocator: std.mem.Allocator, msg: &[]u8): ![]u8;
export fn trimWs(s: &[]u8): &[]u8;
export fn skipWs(s: &[]u8, start: usize): usize;
export fn isIdentChar(ch: u8): bool;
export fn startsWithKeyword(s: &[]u8, pos: usize, kw: &[]u8): bool;
export fn containsFnHeader(s: &[]u8): bool;
export fn findMatchingParen(s: &[]u8, open_idx: usize): usize?;
export fn findMatchingBracket(s: &[]u8, open_idx: usize): usize?;
export class Span {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): Span;
    fn callSite(): Span;
    fn len(): usize;
}

export enum TokenKind {
    Ident,
    StringLit,
    Punct,
    GroupParen,
    GroupBracket,
    GroupBrace
}

export class Token {
    kind: TokenKind,
    text: &[]u8,
    span: Span,
    fn isIdent(expected: &[]u8): bool;
    fn isPunct(ch: u8): bool;
}

export class TokenIter {
    src: &[]u8,
    pos: usize,
    fn init(src: &[]u8): TokenIter;
    fn next(_: auto): Token?;
    fn isEmpty(_: auto): bool;
}

export class CfgAttrPair {
    positive: []u8,
    negative: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildCfgAttrs(allocator: std.mem.Allocator, cfg_expr: &[]u8): !CfgAttrPair;
export fn isConstFunction(func_src: &[]u8): bool;
