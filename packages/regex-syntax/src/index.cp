// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// `@cap/regex-syntax` — Regular expression parser, AST, HIR, literal extractor,
/// UTF-8 automaton range compiler, and complete Unicode 16.0.0 character tables.
///
/// 1:1 port of upstream `crates.io/regex-syntax` v0.8.10.
/// Preserves all legacy zero-allocation validator exports alongside the full
/// AST/HIR/Unicode/Literal API surface.

const FEATURE_UNICODE_PERL: bool = true;

import { ParseResult, Parser } from "./parser.cp";
import { isUnicodeWordCharacter } from "./unicode.cp";
import { isMetaCharacter } from "./legacy.cp";

export * from "./legacy.cp";
export * from "./either.cp";
export * from "./rank.cp";
export * from "./debug.cp";
export * from "./utf8.cp";
export * from "./unicode_tables/index.cp";
export * from "./unicode.cp";
export * from "./ast_mod.cp";
export * from "./ast_visitor.cp";
export * from "./ast_print.cp";
export * from "./ast_parse.cp";
export * from "./hir_interval.cp";
export * from "./hir_mod.cp";
export * from "./hir_visitor.cp";
export * from "./hir_print.cp";
export * from "./hir_literal.cp";
export * from "./hir_translate.cp";
export * from "./error.cp";
export * from "./parser.cp";

/// A convenience routine for parsing a regex using default options.
///
/// Equivalent to `Parser.new().parse(pattern)`.
pub fn parse(pattern: string): ParseResult {
    return Parser.new().parse(pattern);
}

/// Returns `true` if the given Unicode scalar value is a word character (`\w`).
///
/// Uses the Unicode 16.0.0 `PERL_WORD` table when `FEATURE_UNICODE_PERL` is enabled.
@cfg(FEATURE_UNICODE_PERL)
pub fn isWordCharacter(c: u32): bool {
    return isUnicodeWordCharacter(c);
}

/// Returns `true` if `c` is a word character, or `null` if Unicode Perl data is unavailable.
@cfg(FEATURE_UNICODE_PERL)
pub fn tryIsWordCharacter(c: u32): bool? {
    return isUnicodeWordCharacter(c);
}

/// Returns `true` if `c` can be validly escaped with `\` in a regular expression.
///
/// All regex metacharacters and ASCII punctuation characters (excluding control chars
/// and ASCII alphanumerics) are escapeable.
pub fn isEscapeableCharacter(c: u32): bool {
    if (c > 0x7F) {
        return false;
    }
    let b = c as u8;
    if (isMetaCharacter(b)) {
        return true;
    }
    if (b >= 0x21 && b <= 0x2F) { return true; }
    if (b >= 0x3A && b <= 0x40) { return true; }
    if (b >= 0x5B && b <= 0x60) { return true; }
    if (b >= 0x7B && b <= 0x7E) { return true; }
    return false;
}
