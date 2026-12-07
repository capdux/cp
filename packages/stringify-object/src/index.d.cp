// Type definitions for CP

import { JsonValue, JsonField, JsonParser } from "cap:json";
import { isAlpha, isAlnum, hexCharLower } from "cap:ascii";
import { isRegexp } from "is-regexp";
export class StringifyOptions {
    indent: &[]u8,
    single_quotes: bool,
    inline_character_limit: usize?,
    filter: (&(&[]u8, &JsonValue) => bool)?,
}

export fn isIdentifier(name: &[]u8): bool;
export fn isRegexpTag(to_string_tag: &[]u8): bool;
export fn quoteJsString(alloc: std.mem.Allocator, input: &[]u8, single_quotes: bool): ![]u8;
export fn replaceAllAlloc(alloc: std.mem.Allocator, src: &[]u8, needle: &[]u8, repl: &[]u8): ![]u8;
export fn expandWhitespace(alloc: std.mem.Allocator, raw: &[]u8, opts: StringifyOptions, pad: &[]u8, next_pad: &[]u8): ![]u8;
export fn formatNumber(alloc: std.mem.Allocator, v: f64): ![]u8;
export fn hasSeen(seen: &[]usize, addr: usize): bool;
export fn stringifyRec(alloc: std.mem.Allocator, input: &JsonValue, opts: StringifyOptions, pad: &[]u8, seen: &mut std.ArrayList(usize)): []u8 ! AnyErr;
export fn stringifyObject(alloc: std.mem.Allocator, input: &JsonValue, opts: StringifyOptions): ![]u8;
export fn stringifyJson(alloc: std.mem.Allocator, json_src: &[]u8, opts: StringifyOptions): ![]u8;
