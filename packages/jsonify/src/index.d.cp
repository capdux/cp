// Type definitions for CP

import { JsonTag, JsonField, JsonValue, JsonParser, JsonParseOptions, JsonSerializer, JsonSerializeOptions, validateJsonStrict, quoteJsonString } from "cap:json";
export class SyntaxErrorInfo {
    message: &[]u8,
    at: usize,
    line: usize,
    col: usize,
}

export class ParseResult {
    value: JsonValue?,
    err_info: SyntaxErrorInfo?,
    fn isOk(): bool;
}

export class StringifyOptions {
    space_count: usize,
    space_str: (&[]u8)?,
    replacer_keys: (&[]&[]u8)?,
    replacer_fn: (&(std.mem.Allocator, &[]u8, JsonValue) => JsonValue? ! AnyErr)?,
    escape_unicode_controls: bool,
    sort_keys: bool,
}

export fn isValid(text: &[]u8): bool;
export fn parse(alloc: std.mem.Allocator, text: &[]u8): JsonValue ! AnyErr;
export fn parseWithOptions(alloc: std.mem.Allocator, text: &[]u8, opts: JsonParseOptions): JsonValue ! AnyErr;
export fn deinitValue(alloc: std.mem.Allocator, val: JsonValue);
export fn locateSyntaxError(text: &[]u8): SyntaxErrorInfo;
export fn parseSafe(alloc: std.mem.Allocator, text: &[]u8): ParseResult;
export fn walkRevive(alloc: std.mem.Allocator, key: &[]u8, val: JsonValue, reviver: &(std.mem.Allocator, &[]u8, JsonValue) => JsonValue? ! AnyErr): JsonValue? ! AnyErr;
export fn parseWithReviver(alloc: std.mem.Allocator, text: &[]u8, reviver: &(std.mem.Allocator, &[]u8, JsonValue) => JsonValue? ! AnyErr): JsonValue? ! AnyErr;
export fn stringify(alloc: std.mem.Allocator, value: JsonValue): []u8 ! AnyErr;
export fn stringifyPretty(alloc: std.mem.Allocator, value: JsonValue, indent: usize): []u8 ! AnyErr;
export fn isCrockfordEscapableCodepoint(cp: u21): bool;
export fn appendHex4(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, code: u16): void ! AnyErr;
export fn quoteString(alloc: std.mem.Allocator, s: &[]u8, escape_unicode_controls: bool): []u8 ! AnyErr;
export fn appendIndent(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, unit: &[]u8, depth: usize): void ! AnyErr;
export fn formatNumber(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, num: f64): void ! AnyErr;
export fn stringifyNode(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: &[]u8, raw_val: JsonValue, opts: StringifyOptions, indent_unit: &[]u8, depth: usize): bool ! AnyErr;
export fn stringifyWithOptions(alloc: std.mem.Allocator, value: JsonValue, opts: StringifyOptions): []u8 ! AnyErr;
