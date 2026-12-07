// Type definitions for CP

import { toLower } from "cap:ascii";
export fn buildCharClass(): [256]u8;
export class ContentType {
    media_type: string,
    parameters: std.StringHashMapUnmanaged(string),
    owned: std.ArrayListUnmanaged([]u8),
    fn getParam(name: string): string?;
    fn paramCount(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn defaultContentType(): ContentType;
export fn unescapeQuotedPairs(alloc: std.mem.Allocator, header: string, start_in: usize, end: usize): ![]u8;
export fn toLowerAlloc(alloc: std.mem.Allocator, s: string): ![]u8;
export class InternalResult {
    status: HeaderStatus,
    value: ContentType,
}

export fn parseHeader(alloc: std.mem.Allocator, header: string): !InternalResult;
export fn parse(alloc: std.mem.Allocator, header: string): ContentType ! ParseError;
export fn safeParse(alloc: std.mem.Allocator, header: string): ContentType ! std.mem.Allocator.Error;
