// Type definitions for CP

import { UuidError, UuidErrorKind, ParseResult } from "./error.cp";
import { AsciiCase } from "./spec.cp";
import { parseSimpleSimd, parseHyphenatedSimd, parseSimpleFallback, parseHyphenatedFallback } from "./parse.cp";
import { formatSimpleSimd, formatHyphenatedSimd, formatSimpleFallback, formatHyphenatedFallback } from "./format.cp";
export fn stripUrnPrefixOk(src: &[]u8): bool;
export fn parse(src: &[]u8): ParseResult;
export fn parseSimple(src: &[]u8): ParseResult;
export fn parse_simple(src: &[]u8): ParseResult;
export fn parseHyphenated(src: &[]u8): ParseResult;
export fn parse_hyphenated(src: &[]u8): ParseResult;
export fn formatSimple(src: [16]u8, case: AsciiCase): [32]u8;
export fn format_simple(src: [16]u8, case: AsciiCase): [32]u8;
export fn formatHyphenated(src: [16]u8, case: AsciiCase): [36]u8;
export fn format_hyphenated(src: [16]u8, case: AsciiCase): [36]u8;
export fn bytesMatchStr(buf: &[]u8, expected: string): bool;
