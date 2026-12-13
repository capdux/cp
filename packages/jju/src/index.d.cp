// Type definitions for CP

export enum ParseMode {
    json5,
    cjson,
    json
}

export enum ReservedKeys {
    ignore,
    throw_err,
    replace
}

export enum TokenType {
    whitespace,
    comment,
    key,
    literal,
    separator,
    newline
}

export class Token {
    raw: string,
    kind: TokenType,
    stack: []string,
    value: std.json.Value?,
}

export class TokenizeResult {
    tokens: []Token,
    data: std.json.Value,
}

export class ErrorDetail {
    message: []u8,
    row: usize,
    column: usize,
}

export class ParseOptions {
    mode: ParseMode,
    legacy: bool,
    reserved_keys: ReservedKeys,
    reviver: ReviverFn?,
    add_stack: &[]string,
}

export fn formatError(allocator: std.mem.Allocator, input: string, msg: string, position: usize, lineno: usize, column: usize, json5: bool): ![]u8;
export fn parse(allocator: std.mem.Allocator, input: string, options: ParseOptions): std.json.Value ! ParseError;
export fn tokenize(allocator: std.mem.Allocator, input: string, options: ParseOptions): TokenizeResult ! ParseError;
export fn diagnoseError(allocator: std.mem.Allocator, input: string, options: ParseOptions): !ErrorDetail?;
export class StringifyOptions {
    indent: string?,
    quote: u8,
    quote_keys: bool,
    no_trailing_comma: bool,
    ascii: bool,
    mode: ParseMode,
    sort_keys: bool,
    sort_keys_fn: KeyCompareFn?,
    replacer_keys: &[]string,
    prefix: string,
    stringify_key_only: bool,
    split_min: usize,
    split_max: usize,
}

export fn stringifyString(allocator: std.mem.Allocator, s: string, options: StringifyOptions): ![]u8;
export fn stringifyKey(allocator: std.mem.Allocator, key: string, options: StringifyOptions): ![]u8;
export fn normalizeOptions(raw: StringifyOptions): StringifyOptions;
export fn stringify(allocator: std.mem.Allocator, value: std.json.Value, raw_options: StringifyOptions): ![]u8;
export class AnalyzeResult {
    has_whitespace: bool,
    has_comments: bool,
    has_newlines: bool,
    has_trailing_comma: bool,
    indent: []u8,
    newline: []u8,
    quote: u8,
    quote_keys: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn analyzeTokens(allocator: std.mem.Allocator, tokens: &[]Token): !AnalyzeResult;
export fn analyze(allocator: std.mem.Allocator, input: string, options: ParseOptions): !AnalyzeResult;
export class Document {
    arena: std.heap.ArenaAllocator,
    tokens: std.ArrayList(Token),
    data: std.json.Value,
    stringify_opts: StringifyOptions,
    parse_opts: ParseOptions,
    fn init(backing: std.mem.Allocator, text: string, parse_opts: ParseOptions): !Document;
    fn deinit(_: auto);
    fn getRecursive(node: std.json.Value, rest: string): std.json.Value?;
    fn get(path_str: string): std.json.Value?;
    fn has(path_str: string): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn setPath(_: auto, path: &[]string, value_opt: std.json.Value?): !void;
    fn set(_: auto, path_str: string, value: std.json.Value): !void;
    fn unset(_: auto, path_str: string): !void;
    fn diffAndApply(_: auto, path: &mut std.ArrayList(string), old_data: std.json.Value?, new_data: std.json.Value?): void ! AnyErr;
    fn update(_: auto, new_value: std.json.Value): !void;
}

export fn update(allocator: std.mem.Allocator, source: string, new_value: std.json.Value, options: ParseOptions): ![]u8;
export fn diagnoseJsonError(allocator: std.mem.Allocator, text: string): !ErrorDetail?;
export fn parseJson5Buffer(allocator: std.mem.Allocator, content: string): !std.json.Value;
export fn parseJson5File(allocator: std.mem.Allocator, io: std.Io, path: string): !std.json.Value;
export fn isWhiteSpace(cp: u32): bool;
export fn isWhiteSpaceJSON(cp: u32): bool;
export fn isLineTerminator(cp: u32): bool;
export fn isLineTerminatorJSON(cp: u32): bool;
export fn isIdentifierStart(cp: u32): bool;
export fn isIdentifierPart(cp: u32): bool;
