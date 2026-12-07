// Type definitions for CP

export class Param {
    key: &[]u8,
    value: &[]u8,
}

export class CompilerConfig {
    placeholder: &[]u8,
    cache_size: usize,
    enable_cache: bool,
}

export class ParamMatch {
    index: usize,
    end: usize,
    name: (&[]u8)?,
}

export class CachedTree {
    sql: &[]u8,
    tokens: []&[]u8,
}

export class ParseResult {
    parts: []&[]u8,
    tokens: []&[]u8,
    fn deinit(alloc: std.mem.Allocator);
}

export class CompileResult {
    sql: &[]u8,
    values: []&[]u8,
    fn deinit(alloc: std.mem.Allocator);
}

export fn isAlpha(c: u8): bool;
export fn isDigit(c: u8): bool;
export fn findNextParam(query: &[]u8, start_pos: usize): ParamMatch?;
export fn parse(alloc: std.mem.Allocator, query: &[]u8): !ParseResult;
export fn noTrailingColon(s: &[]u8): &[]u8;
export fn joinTree(alloc: std.mem.Allocator, parsed: ParseResult, placeholder: &[]u8): !&[]u8;
export fn lookupParam(params: &[]Param, key: &[]u8): &[]u8;
export fn toArrayParams(alloc: std.mem.Allocator, sql: &[]u8, tokens: &[]&[]u8, params: (&[]Param)?): !CompileResult;
export class Compiler {
    alloc: std.mem.Allocator,
    placeholder: &[]u8,
    cache_size: usize,
    enable_cache: bool,
    cache: std.StringHashMapUnmanaged(CachedTree),
    fn init(alloc: std.mem.Allocator, config: CompilerConfig): Compiler;
    fn deinit();
    fn compile(alloc: std.mem.Allocator, query: &[]u8, params: (&[]Param)?): !CompileResult;
}

export fn toNumbered(alloc: std.mem.Allocator, query: &[]u8, params: &[]Param): !CompileResult;
