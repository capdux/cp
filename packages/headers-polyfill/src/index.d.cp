// Type definitions for CP

import { splitCookiesCount, splitCookiesGet } from "set-cookie-parser";
export class HeaderEntry {
    name: &[]u8,
    value: &[]u8,
}

export fn isTokenChar(c: u8): bool;
export fn isValidHeaderName(value: &[]u8): bool;
export fn isValidHeaderValue(value: &[]u8): bool;
export fn normalizeHeaderValue(value: &[]u8): &[]u8;
export fn normalizeHeaderName(alloc: std.mem.Allocator, name: &[]u8): ![]u8;
export fn normalizeNameBuf(name: &[]u8, buf: []u8): (&[]u8)?;
export fn sortStringLessThan(_ctx: void, a: &[]u8, b: &[]u8): bool;
export class Headers {
    alloc: std.mem.Allocator,
    normalized: std.StringHashMap([]u8),
    raw_names: std.StringHashMap([]u8),
    fn init(alloc: std.mem.Allocator): Headers;
    fn fromEntries(alloc: std.mem.Allocator, list: &[]HeaderEntry): !Headers;
    fn clone(alloc: std.mem.Allocator): !Headers;
    fn deinit(_: auto);
    fn count(): usize;
    fn has(name: &[]u8): bool ! HeaderError;
    fn get(name: &[]u8): (&[]u8)? ! HeaderError;
    fn set(_: auto, name: &[]u8, value: &[]u8): !void;
    fn append(_: auto, name: &[]u8, value: &[]u8): !void;
    fn delete(_: auto, name: &[]u8);
    fn getSetCookie(alloc: std.mem.Allocator): ![]&[]u8;
    fn entries(alloc: std.mem.Allocator): ![]HeaderEntry;
    fn keys(alloc: std.mem.Allocator): ![]&[]u8;
    fn values(alloc: std.mem.Allocator): ![]&[]u8;
    fn raw(alloc: std.mem.Allocator): ![]HeaderEntry;
    fn forEach(alloc: std.mem.Allocator, ctx: (&mut anyopaque)?, cb: HeaderForEachFn): !void;
}

export fn freeEntries(alloc: std.mem.Allocator, list: []HeaderEntry);
export fn freeStringSlice(alloc: std.mem.Allocator, list: []&[]u8);
export fn getRawHeaders(alloc: std.mem.Allocator, headers: &Headers): ![]HeaderEntry;
export fn headersToList(alloc: std.mem.Allocator, headers: &Headers): ![]HeaderEntry;
export fn listToHeaders(alloc: std.mem.Allocator, list: &[]HeaderEntry): !Headers;
export fn headersToString(alloc: std.mem.Allocator, headers: &Headers): ![]u8;
export fn stringToHeaders(alloc: std.mem.Allocator, str: &[]u8): !Headers;
export fn headersToObject(alloc: std.mem.Allocator, headers: &Headers): !std.StringHashMap([]u8);
export fn objectToHeaders(alloc: std.mem.Allocator, obj: &std.StringHashMap([]u8)): !Headers;
export fn flattenHeadersList(alloc: std.mem.Allocator, list: &[]HeaderEntry): ![]HeaderEntry;
export fn freeHeadersObject(alloc: std.mem.Allocator, map: &mut std.StringHashMap([]u8));
