// Type definitions for CP

import { Dialect, IndentKind, Indent, NamedParam, QueryParamsKind, QueryParams, FormatOptions, SpanInfo, TokenKind, PlaceholderKindTag, PlaceholderKey, Token } from "./types.cp";
import { tokenize, freeTokens } from "./tokenizer.cp";
import { formatTokens, checkFmtOff } from "./formatter.cp";
export fn format(alloc: std.mem.Allocator, query: &[]u8, params: QueryParams, options: FormatOptions): ![]u8;
export fn formatDefault(alloc: std.mem.Allocator, query: &[]u8): ![]u8;
