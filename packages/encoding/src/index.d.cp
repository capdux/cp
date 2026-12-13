// Type definitions for CP

import { Charset, parseCharset, decodeToUtf8, encodeFromUtf8 } from "../../iconv-lite/src/index.cp";
export fn isDigits(s: string): bool;
export fn stripOptSep(s: string): string;
export fn fmtPrefixed(alloc: std.mem.Allocator, prefix: string, digits: string): !string;
export fn checkEncoding(alloc: std.mem.Allocator, name: string): !string;
export fn convertIconvLite(alloc: std.mem.Allocator, input: &[]u8, to: string, from_enc: string): ![]u8;
export fn convert(alloc: std.mem.Allocator, input: &[]u8, to: string, from_enc: string): ![]u8;
