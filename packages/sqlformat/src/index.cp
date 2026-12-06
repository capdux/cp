// Source: crates.io/sqlformat@0.5.1 (https://github.com/shssoichiro/sqlformat-rs, MIT OR Apache-2.0) | Upstream LOC: 2637 -> CP LOC: 2558 (97.0%)
//
// Formats whitespace in a SQL string to make it easier to read, with support
// for Generic, PostgreSql, and SQLServer dialects, named/indexed query
// parameter substitution, inline blocks, keyword uppercasing, and
// `-- fmt: off` / `-- fmt: on` directives.
//
// 1:1 port of `crates.io/sqlformat@0.5.1`.

const std = @import("std");
import {
    Dialect,
    IndentKind,
    Indent,
    NamedParam,
    QueryParamsKind,
    QueryParams,
    FormatOptions,
    SpanInfo,
    TokenKind,
    PlaceholderKindTag,
    PlaceholderKey,
    Token,
} from "./types.cp";
import { tokenize, freeTokens } from "./tokenizer.cp";
import { formatTokens, checkFmtOff } from "./formatter.cp";

export {
    Dialect,
    IndentKind,
    Indent,
    NamedParam,
    QueryParamsKind,
    QueryParams,
    FormatOptions,
    SpanInfo,
    TokenKind,
    PlaceholderKindTag,
    PlaceholderKey,
    Token,
} from "./types.cp";

export { Params } from "./params.cp";
export { IndentType, TopLevelEntry, PreviousTokens, Indentation } from "./indentation.cp";
export { BlockInfo, InlineBlock, isForbiddenToken } from "./inline_block.cp";
export {
    isAsciiSpace,
    isAsciiAlnum,
    isAsciiDigit,
    isWordByte,
    toAsciiUpper,
    toAsciiLower,
    eqIgnoreAsciiCase,
    startsWithIgnoreAsciiCase,
    matchKeywordPattern,
    matchFirstKeyword,
    TOP_LEVEL_KEYWORDS,
    JOIN_KEYWORDS,
    NEWLINE_AFTER_KEYWORDS,
    NEWLINE_RESERVED_KEYWORDS,
    TOP_LEVEL_NO_INDENT_KEYWORDS,
    PLAIN_RESERVED_TWO_KEYWORDS,
    PLAIN_RESERVED_ONE_KEYWORDS,
} from "./keywords.cp";
export { tokenize, freeTokens } from "./tokenizer.cp";
export { checkFmtOff, formatTokens, Formatter } from "./formatter.cp";

/// Formats whitespace in a SQL string to make it easier to read.
/// Optionally replaces parameter placeholders with `params`.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn format(
    alloc: std.mem.Allocator,
    query: []const u8,
    params: QueryParams,
    options: FormatOptions,
): ![]u8 {
    const named_placeholders = params.isNamed();
    let mut_tokens = try tokenize(alloc, query, named_placeholders, options);
    defer freeTokens(alloc, &mut_tokens);
    return formatTokens(alloc, mut_tokens.items, params, options);
}

/// Convenience helper that formats a SQL query with `QueryParams.none()` and `FormatOptions.default()`.
pub fn formatDefault(alloc: std.mem.Allocator, query: []const u8): ![]u8 {
    return format(alloc, query, QueryParams.none(), FormatOptions.default());
}
