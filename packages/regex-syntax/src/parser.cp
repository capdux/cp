// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Convenience combined regex parser (`ParserBuilder` and `Parser`).
///
/// Combines `ast_parse::AstParser` and `hir_translate::Translator` into a single
/// ergonomic API that parses a regex pattern string directly into an `HirArena`.
/// 1:1 port of upstream `regex_syntax::parser`.

import { AstParser, AstParserBuilder } from "./ast_parse.cp";
import { RegexError } from "./error.cp";
import { HirArena } from "./hir_mod.cp";
import { Translator, TranslatorBuilder } from "./hir_translate.cp";

/// Result returned by `Parser.parse`.
pub struct ParseResult {
    /// `true` if parsing and translation both succeeded.
    pub ok: bool,
    /// Resulting HIR arena when `ok == true`.
    pub hir: HirArena,
    /// Unified parse/translate error when `ok == false`.
    pub err: RegexError,
}

/// A builder for a combined regular expression parser (`AstParser` + `Translator`).
///
/// Mirrors `regex_syntax::ParserBuilder`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ParserBuilder {
    /// Underlying AST parser builder.
    pub ast: AstParserBuilder,
    /// Underlying HIR translator builder.
    pub hir: TranslatorBuilder,

    /// Creates a new `ParserBuilder` with default configuration.
    pub static fn new(): ParserBuilder {
        return ParserBuilder {
            ast: AstParserBuilder.new(),
            hir: TranslatorBuilder.new(),
        };
    }

    /// Sets the nesting limit for the AST parser.
    pub fn nestLimit(*_, limit: u32): ParserBuilder {
        let _a = _.ast.nestLimit(limit);
        return *_;
    }

    /// Enables or disables octal escape syntax.
    pub fn octal(*_, yes: bool): ParserBuilder {
        let _a = _.ast.octalEnabled(yes);
        return *_;
    }

    /// Enables or disables ignore-whitespace (`x`) mode.
    pub fn ignoreWhitespace(*_, yes: bool): ParserBuilder {
        let _a = _.ast.ignoreWhitespace(yes);
        return *_;
    }

    /// Enables or disables UTF-8 validation mode.
    pub fn utf8(*_, yes: bool): ParserBuilder {
        let _h = _.hir.utf8Mode(yes);
        return *_;
    }

    /// Sets the line terminator byte for `.` and `(?m)`.
    pub fn lineTerminator(*_, byte: u8): ParserBuilder {
        let _h = _.hir.lineTerminator(byte);
        return *_;
    }

    /// Enables or disables case-insensitive (`i`) matching.
    pub fn caseInsensitive(*_, yes: bool): ParserBuilder {
        let _h = _.hir.caseInsensitive(yes);
        return *_;
    }

    /// Enables or disables multi-line (`m`) mode.
    pub fn multiLine(*_, yes: bool): ParserBuilder {
        let _h = _.hir.multiLine(yes);
        return *_;
    }

    /// Enables or disables dot-matches-new-line (`s`) mode.
    pub fn dotMatchesNewLine(*_, yes: bool): ParserBuilder {
        let _h = _.hir.dotMatchesNewLine(yes);
        return *_;
    }

    /// Enables or disables CRLF (`R`) mode.
    pub fn crlf(*_, yes: bool): ParserBuilder {
        let _h = _.hir.crlfMode(yes);
        return *_;
    }

    /// Enables or disables swap-greed (`U`) mode.
    pub fn swapGreed(*_, yes: bool): ParserBuilder {
        let _h = _.hir.swapGreed(yes);
        return *_;
    }

    /// Enables or disables Unicode (`u`) mode.
    pub fn unicode(*_, yes: bool): ParserBuilder {
        let _h = _.hir.unicodeMode(yes);
        return *_;
    }

    /// Builds a `Parser` from this builder's configuration.
    pub fn build(): Parser {
        return Parser {
            ast: _.ast.build(),
            hir: _.hir.build(),
        };
    }
}

/// A convenience regular expression parser that produces an `HirArena` directly.
///
/// Mirrors `regex_syntax::Parser`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Parser {
    /// AST parser instance.
    pub ast: AstParser,
    /// HIR translator instance.
    pub hir: Translator,

    /// Creates a new `Parser` with default configuration.
    pub static fn new(): Parser {
        return ParserBuilder.new().build();
    }

    /// Parses `pattern` into an AST and immediately translates it into an HIR.
    pub fn parse(pattern: string): ParseResult {
        let ast_res = _.ast.parse(pattern);
        if (!ast_res.ok) {
            return ParseResult {
                ok: false,
                hir: HirArena.new(),
                err: RegexError.fromParse(ast_res.err),
            };
        }
        let hir_res = _.hir.translate(pattern, ast_res.arena);
        if (!hir_res.ok) {
            return ParseResult {
                ok: false,
                hir: hir_res.arena,
                err: RegexError.fromTranslate(hir_res.err),
            };
        }
        return ParseResult {
            ok: true,
            hir: hir_res.arena,
            err: RegexError.fromTranslate(hir_res.err),
        };
    }
}
