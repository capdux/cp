// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// CSS Syntax Level 3 rule list, stylesheet, and declaration list parsers
// (1:1 port of rules_and_declarations.rs).
// Reference: https://drafts.csswg.org/css-syntax/#parsing

import { Vec } from "cap:collections";
import {
    CowRcStr,
    CssBuffer,
    strStartsWith,
} from "./cow_rc_str.cp";
import {
    BlockType,
    ParserState,
    SourceLocation,
    Token,
    TokenKind,
} from "./tokenizer.cp";
import {
    BasicParseError,
    BasicParseErrorKind,
    DELIM_CURLY_BRACKET_BLOCK,
    DELIM_SEMICOLON,
    Delimiters,
    ParseError,
    ParseUntilErrorBehavior,
    Parser,
    UnitResult,
    consumeUntilEndOfBlock,
    locNewError,
    locNewUnexpectedTokenError,
} from "./parser.cp";

// ============================================================================
// !important parser
// ============================================================================

/// Parse `!important`.
///
/// Mirrors Rust `cssparser::parse_important`.
/// Typical usage is trying `parse_important(input)` at the end of a declaration value.
pub fn parse_important(input: *Parser): UnitResult {
    return parseImportant(input);
}

/// CamelCase alias of `parse_important`.
pub fn parseImportant(input: *Parser): UnitResult {
    const bang = input.expectDelim('!');
    if (!bang.is_ok) {
        return bang;
    }
    return input.expectIdentMatching("important");
}

// ============================================================================
// Parsed Rule & Declaration Data Structures
// ============================================================================

/// A parsed CSS property declaration (`name: value [!important]`).
@[Clone, Debug]
pub struct CssDeclaration {
    /// Unescaped property name.
    pub name: CowRcStr,
    /// Raw source slice of the declaration value (excluding trailing `!important` if stripped).
    pub value: string,
    /// Whether `!important` was present at the end of the declaration.
    pub important: bool,
    /// Source location where the declaration started.
    pub location: SourceLocation,
}

/// Intermediate prelude representation for an at-rule or qualified rule.
@[Clone, Debug]
pub struct RulePrelude {
    /// At-rule name (for at-rules) or empty string (for qualified rules).
    pub name: CowRcStr,
    /// Raw source slice of the prelude tokens.
    pub prelude_slice: string,
    /// Source location where the rule started.
    pub location: SourceLocation,
}

/// Discriminant distinguishing declarations, at-rules, and qualified rules in a rule body.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CssRuleItemKind: u8 {
    /// A CSS property declaration (`color: red`).
    Declaration = 0,
    /// A CSS at-rule (`@media ... { ... }` or `@import "...";`).
    AtRule = 1,
    /// A CSS qualified rule (`div.foo { ... }`).
    QualifiedRule = 2,
}

/// A finished CSS rule or declaration produced by `RuleBodyParser` / `StyleSheetParser`.
@[Clone, Debug]
pub struct CssRuleItem {
    /// Discriminant tag.
    pub kind: CssRuleItemKind,
    /// Declaration name or at-rule name (empty for qualified rules).
    pub name: CowRcStr,
    /// Prelude slice (for rules) or value slice (for declarations).
    pub prelude_or_value: string,
    /// Raw block contents inside `{ ... }` (empty for blockless at-rules and declarations).
    pub block_slice: string,
    /// Whether the at-rule had a `{ ... }` block.
    pub has_block: bool,
    /// Whether `!important` was present (declarations only).
    pub important: bool,
    /// Source location where the item started.
    pub location: SourceLocation,

    /// Construct a `Declaration` item.
    pub static fn declaration(decl: CssDeclaration): CssRuleItem {
        return CssRuleItem{
            kind: CssRuleItemKind.Declaration,
            name: decl.name,
            prelude_or_value: decl.value,
            block_slice: "",
            has_block: false,
            important: decl.important,
            location: decl.location,
        };
    }

    /// Construct an `AtRule` item.
    pub static fn atRule(
        name: CowRcStr,
        prelude_slice: string,
        block_slice: string,
        has_block: bool,
        location: SourceLocation,
    ): CssRuleItem {
        return CssRuleItem{
            kind: CssRuleItemKind.AtRule,
            name: name,
            prelude_or_value: prelude_slice,
            block_slice: block_slice,
            has_block: has_block,
            important: false,
            location: location,
        };
    }

    /// Construct a `QualifiedRule` item.
    pub static fn qualifiedRule(
        prelude_slice: string,
        block_slice: string,
        location: SourceLocation,
    ): CssRuleItem {
        return CssRuleItem{
            kind: CssRuleItemKind.QualifiedRule,
            name: CowRcStr.empty(),
            prelude_or_value: prelude_slice,
            block_slice: block_slice,
            has_block: true,
            important: false,
            location: location,
        };
    }
}

/// Result of parsing a single rule or declaration.
@[Clone, Debug]
pub struct RuleItemResult {
    /// Whether parsing succeeded.
    pub is_ok: bool,
    /// Parsed rule/declaration when `is_ok == true`.
    pub ok_val: CssRuleItem,
    /// Error details when `is_ok == false`.
    pub err_val: ParseError,
    /// Raw source slice of the invalid rule/declaration when `is_ok == false`.
    pub err_slice: string,

    pub static fn ok(item: CssRuleItem): RuleItemResult {
        return RuleItemResult{
            is_ok: true,
            ok_val: item,
            err_val: ParseError.fromBasic(BasicParseError.endOfInput(SourceLocation.defaultLoc())),
            err_slice: "",
        };
    }

    pub static fn err(e: ParseError, slice: string): RuleItemResult {
        return RuleItemResult{
            is_ok: false,
            ok_val: CssRuleItem.qualifiedRule("", "", SourceLocation.defaultLoc()),
            err_val: e,
            err_slice: slice,
        };
    }
}

/// Result of parsing a rule prelude.
@[Clone, Debug]
pub struct PreludeResult {
    /// Whether parsing succeeded.
    pub is_ok: bool,
    /// Parsed prelude when `is_ok == true`.
    pub ok_val: RulePrelude,
    /// Error details when `is_ok == false`.
    pub err_val: ParseError,

    pub static fn ok(p: RulePrelude): PreludeResult {
        return PreludeResult{
            is_ok: true,
            ok_val: p,
            err_val: ParseError.fromBasic(BasicParseError.endOfInput(SourceLocation.defaultLoc())),
        };
    }

    pub static fn err(e: ParseError): PreludeResult {
        return PreludeResult{
            is_ok: false,
            ok_val: RulePrelude{
                name: CowRcStr.empty(),
                prelude_slice: "",
                location: SourceLocation.defaultLoc(),
            },
            err_val: e,
        };
    }
}

// ============================================================================
// Core CSS Parser Traits (1:1 port of the 4 traits in rules_and_declarations.rs)
// ============================================================================

/// A trait to provide parsing of declaration values (e.g. style rule properties
/// or `@font-face` descriptors).
///
/// Mirrors Rust `cssparser::DeclarationParser<'i>`.
pub trait DeclarationParser {
    /// Parse the value of a declaration with the given `name`.
    fn parseValue(
        *_,
        name: CowRcStr,
        input: *Parser,
        declaration_start: ParserState,
    ): RuleItemResult;
}

/// A trait to provide parsing of CSS at-rules (`@media`, `@import`, `@font-face`, ...).
///
/// Mirrors Rust `cssparser::AtRuleParser<'i>`.
pub trait AtRuleParser {
    /// Parse the prelude of an at-rule with the given `name`.
    fn parsePrelude(*_, name: CowRcStr, input: *Parser): PreludeResult;

    /// Finish an at-rule that has no `{ ... }` block (terminated by `;` or EOF).
    fn ruleWithoutBlock(*_, prelude: RulePrelude, start: ParserState): CssRuleItem?;

    /// Parse the `{ ... }` block body of an at-rule.
    fn parseBlock(*_, prelude: RulePrelude, start: ParserState, input: *Parser): RuleItemResult;
}

/// A trait to provide parsing of CSS qualified rules (e.g. style rules or keyframe rules).
///
/// Mirrors Rust `cssparser::QualifiedRuleParser<'i>`.
pub trait QualifiedRuleParser {
    /// Parse the prelude of a qualified rule (e.g. a selector list).
    fn parseQualifiedPrelude(*_, input: *Parser): PreludeResult;

    /// Parse the `{ ... }` block body of a qualified rule.
    fn parseQualifiedBlock(
        *_,
        prelude: RulePrelude,
        start: ParserState,
        input: *Parser,
    ): RuleItemResult;
}

/// A combined trait for parsing items inside a CSS rule body (declarations,
/// nested qualified rules, and nested at-rules).
///
/// Mirrors Rust `cssparser::RuleBodyItemParser<'i, DeclOrRule, Error>`.
pub trait RuleBodyItemParser {
    /// Whether to attempt parsing declarations inside this rule body.
    fn parseDeclarations(): bool;

    /// Whether to attempt parsing nested qualified rules inside this rule body.
    fn parseQualified(): bool;
}

// ============================================================================
// Built-in General-Purpose RawCssParser Implementation
// ============================================================================

/// Configurable CSS rule & declaration parser implementing `DeclarationParser`,
/// `AtRuleParser`, `QualifiedRuleParser`, and `RuleBodyItemParser`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RawCssParser {
    /// Enable parsing declarations in rule bodies.
    pub allow_declarations: bool,
    /// Enable parsing nested qualified rules in rule bodies.
    pub allow_qualified: bool,
    /// Enable parsing at-rules.
    pub allow_at_rules: bool,

    /// Create a parser accepting declarations, qualified rules, and at-rules.
    pub static fn new(): RawCssParser {
        return RawCssParser{
            allow_declarations: true,
            allow_qualified: true,
            allow_at_rules: true,
        };
    }

    /// Create a declaration-list-only parser (no nested qualified rules).
    pub static fn declarationsOnly(): RawCssParser {
        return RawCssParser{
            allow_declarations: true,
            allow_qualified: false,
            allow_at_rules: true,
        };
    }

    /// Create a stylesheet-level rule parser (qualified rules + at-rules).
    pub static fn stylesheetRules(): RawCssParser {
        return RawCssParser{
            allow_declarations: false,
            allow_qualified: true,
            allow_at_rules: true,
        };
    }
}

fn consumeAllRemainingSlice(input: *Parser): string {
    const start_pos = input.position();
    while (true) {
        const res = input.nextIncludingWhitespaceAndComments();
        if (!res.is_ok) {
            break;
        }
    }
    return input.sliceFrom(start_pos);
}

fn trimAsciiSpaces(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\n' || s[start] == '\r' || s[start] == 0x0C)) {
        start += 1;
    }
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\n' || s[end - 1] == '\r' || s[end - 1] == 0x0C)) {
        end -= 1;
    }
    return s[start..end];
}

impl DeclarationParser for RawCssParser {
    pub fn parseValue(
        *_,
        name: CowRcStr,
        input: *Parser,
        declaration_start: ParserState,
    ): RuleItemResult {
        if (!_.allow_declarations) {
            return RuleItemResult.err(
                input.newError(BasicParseErrorKind.unexpectedToken(Token.ident(name))),
                "",
            );
        }
        input.skipWhitespace();
        const val_start = input.position();
        let val_end = val_start;
        let is_important = false;

        while (true) {
            const before = input.state();
            const imp = parseImportant(input);
            if (imp.is_ok && input.isExhausted()) {
                is_important = true;
                break;
            }
            input.reset(before);
            const tok_res = input.nextIncludingWhitespaceAndComments();
            if (!tok_res.is_ok) {
                break;
            }
            val_end = input.position();
        }

        const raw_val = trimAsciiSpaces(input.slice(val_start, val_end));
        return RuleItemResult.ok(CssRuleItem.declaration(CssDeclaration{
            name: name,
            value: raw_val,
            important: is_important,
            location: declaration_start.sourceLocation(),
        }));
    }
}

impl AtRuleParser for RawCssParser {
    pub fn parsePrelude(*_, name: CowRcStr, input: *Parser): PreludeResult {
        if (!_.allow_at_rules) {
            return PreludeResult.err(input.newError(BasicParseErrorKind.atRuleInvalid(name)));
        }
        const loc = input.currentSourceLocation();
        const slice = trimAsciiSpaces(consumeAllRemainingSlice(input));
        return PreludeResult.ok(RulePrelude{
            name: name,
            prelude_slice: slice,
            location: loc,
        });
    }

    pub fn ruleWithoutBlock(*_, prelude: RulePrelude, start: ParserState): CssRuleItem? {
        if (!_.allow_at_rules) {
            return null;
        }
        return CssRuleItem.atRule(
            prelude.name,
            prelude.prelude_slice,
            "",
            false,
            start.sourceLocation(),
        );
    }

    pub fn parseBlock(*_, prelude: RulePrelude, start: ParserState, input: *Parser): RuleItemResult {
        if (!_.allow_at_rules) {
            return RuleItemResult.err(input.newError(BasicParseErrorKind.atRuleBodyInvalid()), "");
        }
        const block_slice = consumeAllRemainingSlice(input);
        return RuleItemResult.ok(CssRuleItem.atRule(
            prelude.name,
            prelude.prelude_slice,
            block_slice,
            true,
            start.sourceLocation(),
        ));
    }
}

impl QualifiedRuleParser for RawCssParser {
    pub fn parseQualifiedPrelude(*_, input: *Parser): PreludeResult {
        if (!_.allow_qualified) {
            return PreludeResult.err(input.newError(BasicParseErrorKind.qualifiedRuleInvalid()));
        }
        const loc = input.currentSourceLocation();
        const slice = trimAsciiSpaces(consumeAllRemainingSlice(input));
        return PreludeResult.ok(RulePrelude{
            name: CowRcStr.empty(),
            prelude_slice: slice,
            location: loc,
        });
    }

    pub fn parseQualifiedBlock(
        *_,
        prelude: RulePrelude,
        start: ParserState,
        input: *Parser,
    ): RuleItemResult {
        if (!_.allow_qualified) {
            return RuleItemResult.err(input.newError(BasicParseErrorKind.qualifiedRuleInvalid()), "");
        }
        const block_slice = consumeAllRemainingSlice(input);
        return RuleItemResult.ok(CssRuleItem.qualifiedRule(
            prelude.prelude_slice,
            block_slice,
            start.sourceLocation(),
        ));
    }
}

impl RuleBodyItemParser for RawCssParser {
    pub fn parseDeclarations(): bool {
        return _.allow_declarations;
    }

    pub fn parseQualified(): bool {
        return _.allow_qualified;
    }
}

// ============================================================================
// RuleBodyParser & StyleSheetParser (1:1 port of rules_and_declarations.rs)
// ============================================================================

/// Iterator for parsing CSS rule bodies and declaration lists.
///
/// Mirrors Rust `cssparser::RuleBodyParser`.
/// Reference: https://drafts.csswg.org/css-syntax/#consume-a-blocks-contents
pub struct RuleBodyParser {
    /// The CSS token parser positioned inside the block body.
    pub input: *Parser,
    /// The rule/declaration item parser.
    pub parser: *RawCssParser,

    /// Create a new `RuleBodyParser` for `input` and `parser`.
    pub static fn new(input: *Parser, parser: *RawCssParser): RuleBodyParser {
        return RuleBodyParser{
            input: input,
            parser: parser,
        };
    }

    /// Parse and return the next declaration, at-rule, or nested qualified rule,
    /// or `null` when the block body is exhausted.
    pub fn next(*_): RuleItemResult? {
        while (true) {
            _.input.skipWhitespace();
            const start = _.input.state();
            const res = _.input.nextIncludingWhitespaceAndComments();
            if (!res.is_ok) {
                return null;
            }
            const tok = res.ok_val;
            if (tok.kind == TokenKind.CloseCurlyBracket
                || tok.kind == TokenKind.WhiteSpace
                || tok.kind == TokenKind.Semicolon
                || tok.kind == TokenKind.Comment)
            {
                continue;
            }
            if (tok.kind == TokenKind.AtKeyword) {
                return parseAtRule(start, tok.text, _.input, _.parser);
            }
            if (tok.kind == TokenKind.Ident && _.parser.parseDeclarations()) {
                const name = tok.text;
                const parse_qual = _.parser.parseQualified();
                const err_behavior = if (parse_qual) ParseUntilErrorBehavior.Stop else ParseUntilErrorBehavior.Consume;

                let sub = _.input.enterDelimited(DELIM_SEMICOLON);
                let decl_res = RuleItemResult.err(
                    sub.newError(BasicParseErrorKind.endOfInput()),
                    "",
                );
                const colon_res = sub.expectColon();
                if (colon_res.is_ok) {
                    decl_res = _.parser.parseValue(name, *sub, start);
                    if (decl_res.is_ok) {
                        const ex = sub.expectExhausted();
                        if (!ex.is_ok) {
                            decl_res = RuleItemResult.err(ParseError.fromBasic(ex.err_val), "");
                        }
                    }
                } else {
                    decl_res = RuleItemResult.err(ParseError.fromBasic(colon_res.err_val), "");
                }

                if (!(err_behavior == ParseUntilErrorBehavior.Stop && !decl_res.is_ok)) {
                    _.input.finishDelimited(DELIM_SEMICOLON, sub.at_start_of);
                    _.input.consumeDelimiterAfter(DELIM_SEMICOLON);
                }

                if (!decl_res.is_ok && parse_qual) {
                    _.input.reset(start);
                    const qual = parseQualifiedRule(start, _.input, _.parser, true);
                    if (qual.is_ok) {
                        return qual;
                    }
                }
                if (!decl_res.is_ok) {
                    return RuleItemResult.err(decl_res.err_val, _.input.sliceFrom(start.position()));
                }
                return decl_res;
            }

            if (_.parser.parseQualified()) {
                _.input.reset(start);
                const nested = _.parser.parseDeclarations();
                const qual = parseQualifiedRule(start, _.input, _.parser, nested);
                if (!qual.is_ok) {
                    return RuleItemResult.err(qual.err_val, _.input.sliceFrom(start.position()));
                }
                return qual;
            }

            let sub = _.input.enterDelimited(DELIM_SEMICOLON);
            _.input.finishDelimited(DELIM_SEMICOLON, sub.at_start_of);
            _.input.consumeDelimiterAfter(DELIM_SEMICOLON);
            return RuleItemResult.err(
                locNewUnexpectedTokenError(start.sourceLocation(), tok),
                _.input.sliceFrom(start.position()),
            );
        }
        return null;
    }
}

/// Iterator for parsing top-level rules in a CSS stylesheet.
///
/// Mirrors Rust `cssparser::StyleSheetParser`.
pub struct StyleSheetParser {
    /// The CSS token parser for the stylesheet.
    pub input: *Parser,
    /// The rule parser handling at-rules and qualified rules.
    pub parser: *RawCssParser,
    /// Whether at least one rule has been seen (used to ignore leading `@charset`).
    pub any_rule_so_far: bool,

    /// Create a new `StyleSheetParser` for `input` and `parser`.
    pub static fn new(input: *Parser, parser: *RawCssParser): StyleSheetParser {
        return StyleSheetParser{
            input: input,
            parser: parser,
            any_rule_so_far: false,
        };
    }

    /// Parse and return the next top-level rule, or `null` at end of stylesheet.
    pub fn next(*_): RuleItemResult? {
        while (true) {
            _.input.skipCdcAndCdo();
            const start = _.input.state();
            const nb = _.input.nextByte();
            if (nb == null) {
                return null;
            }

            let has_at_kw = false;
            let at_kw_name = CowRcStr.empty();
            if (b := nb) {
                if (b == '@') {
                    const tok_res = _.input.nextIncludingWhitespaceAndComments();
                    if (tok_res.is_ok && tok_res.ok_val.kind == TokenKind.AtKeyword) {
                        has_at_kw = true;
                        at_kw_name = tok_res.ok_val.text;
                    } else {
                        _.input.reset(start);
                    }
                }
            }

            if (has_at_kw) {
                const first_rule = !_.any_rule_so_far;
                _.any_rule_so_far = true;
                if (first_rule && at_kw_name.eqIgnoreAsciiCase("charset")) {
                    const delims = DELIM_SEMICOLON.bitor(DELIM_CURLY_BRACKET_BLOCK);
                    let sub = _.input.enterDelimited(delims);
                    _.input.finishDelimited(delims, sub.at_start_of);
                    _.input.consumeDelimiterAfter(delims);
                    continue;
                }
                return parseAtRule(start, at_kw_name, _.input, _.parser);
            }

            _.any_rule_so_far = true;
            const res = parseQualifiedRule(start, _.input, _.parser, false);
            if (!res.is_ok) {
                return RuleItemResult.err(res.err_val, _.input.sliceFrom(start.position()));
            }
            return res;
        }
        return null;
    }
}

// ============================================================================
// Standalone Rule & Declaration Entry Points
// ============================================================================

/// Parse a single CSS declaration (such as inside `@supports (display: grid)`).
///
/// Mirrors Rust `cssparser::parse_one_declaration`.
pub fn parse_one_declaration(input: *Parser, parser: *RawCssParser): RuleItemResult {
    return parseOneDeclaration(input, parser);
}

/// CamelCase alias of `parse_one_declaration`.
pub fn parseOneDeclaration(input: *Parser, parser: *RawCssParser): RuleItemResult {
    const start = input.state();
    const start_pos = input.position();
    const ident_res = input.expectIdent();
    if (!ident_res.is_ok) {
        return RuleItemResult.err(ParseError.fromBasic(ident_res.err_val), input.sliceFrom(start_pos));
    }
    const colon_res = input.expectColon();
    if (!colon_res.is_ok) {
        return RuleItemResult.err(ParseError.fromBasic(colon_res.err_val), input.sliceFrom(start_pos));
    }
    const val_res = parser.parseValue(ident_res.ok_val, input, start);
    if (!val_res.is_ok) {
        return RuleItemResult.err(val_res.err_val, input.sliceFrom(start_pos));
    }
    const ex = input.expectExhausted();
    if (!ex.is_ok) {
        return RuleItemResult.err(ParseError.fromBasic(ex.err_val), input.sliceFrom(start_pos));
    }
    return val_res;
}

/// Parse a single CSS rule (such as for CSSOM's `CSSStyleSheet.insertRule`).
///
/// Mirrors Rust `cssparser::parse_one_rule`.
pub fn parse_one_rule(input: *Parser, parser: *RawCssParser): RuleItemResult {
    return parseOneRule(input, parser);
}

/// CamelCase alias of `parse_one_rule`.
pub fn parseOneRule(input: *Parser, parser: *RawCssParser): RuleItemResult {
    input.skipWhitespace();
    const start = input.state();
    let has_at_kw = false;
    let at_kw_name = CowRcStr.empty();

    if (b := input.nextByte()) {
        if (b == '@') {
            const tok_res = input.nextIncludingWhitespaceAndComments();
            if (!tok_res.is_ok) {
                return RuleItemResult.err(ParseError.fromBasic(tok_res.err_val), "");
            }
            if (tok_res.ok_val.kind == TokenKind.AtKeyword) {
                has_at_kw = true;
                at_kw_name = tok_res.ok_val.text;
            } else {
                input.reset(start);
            }
        }
    }

    let res = if (has_at_kw)
        parseAtRule(start, at_kw_name, input, parser)
    else
        parseQualifiedRule(start, input, parser, false);

    if (!res.is_ok) {
        return res;
    }
    const ex = input.expectExhausted();
    if (!ex.is_ok) {
        return RuleItemResult.err(ParseError.fromBasic(ex.err_val), input.sliceFrom(start.position()));
    }
    return res;
}

fn parseAtRule(
    start: ParserState,
    name: CowRcStr,
    input: *Parser,
    parser: *RawCssParser,
): RuleItemResult {
    const delims = DELIM_SEMICOLON.bitor(DELIM_CURLY_BRACKET_BLOCK);
    let sub = input.enterDelimited(delims);
    let prelude_res = parser.parsePrelude(name, *sub);
    if (prelude_res.is_ok) {
        const ex = sub.expectExhausted();
        if (!ex.is_ok) {
            prelude_res = PreludeResult.err(ParseError.fromBasic(ex.err_val));
        }
    }
    input.finishDelimited(delims, sub.at_start_of);

    if (prelude_res.is_ok) {
        const next_res = input.next();
        if (!next_res.is_ok || next_res.ok_val.kind == TokenKind.Semicolon) {
            if (item := parser.ruleWithoutBlock(prelude_res.ok_val, start)) {
                return RuleItemResult.ok(item);
            }
            return RuleItemResult.err(
                input.newUnexpectedTokenError(Token.simple(TokenKind.Semicolon)),
                input.sliceFrom(start.position()),
            );
        }
        if (next_res.ok_val.kind == TokenKind.CurlyBracketBlock) {
            if (nested_opt := input.enterNestedBlock()) {
                let nested = nested_opt;
                let block_res = parser.parseBlock(prelude_res.ok_val, start, *nested);
                if (block_res.is_ok) {
                    const ex = nested.expectExhausted();
                    if (!ex.is_ok) {
                        block_res = RuleItemResult.err(ParseError.fromBasic(ex.err_val), "");
                    }
                }
                if (bt := nested.at_start_of) {
                    consumeUntilEndOfBlock(bt, *nested.input.tokenizer);
                }
                consumeUntilEndOfBlock(BlockType.CurlyBracket, *input.input.tokenizer);
                if (!block_res.is_ok) {
                    return RuleItemResult.err(block_res.err_val, input.sliceFrom(start.position()));
                }
                return block_res;
            }
        }
        return RuleItemResult.err(
            input.newError(BasicParseErrorKind.atRuleBodyInvalid()),
            input.sliceFrom(start.position()),
        );
    }

    const end_pos = input.position();
    * = input.next();
    return RuleItemResult.err(prelude_res.err_val, input.slice(start.position(), end_pos));
}

fn looksLikeACustomProperty(input: *Parser): bool {
    const ident_res = input.expectIdent();
    if (!ident_res.is_ok) {
        return false;
    }
    return ident_res.ok_val.startsWith("--") && input.expectColon().is_ok;
}

fn parseQualifiedRule(
    start: ParserState,
    input: *Parser,
    parser: *RawCssParser,
    nested: bool,
): RuleItemResult {
    input.skipWhitespace();
    const st = input.state();
    if (looksLikeACustomProperty(input)) {
        const delims = if (nested) DELIM_SEMICOLON else DELIM_CURLY_BRACKET_BLOCK;
        let sub = input.enterDelimited(delims);
        input.finishDelimited(delims, sub.at_start_of);
        input.consumeDelimiterAfter(delims);
        return RuleItemResult.err(
            locNewError(st.sourceLocation(), BasicParseErrorKind.qualifiedRuleInvalid()),
            "",
        );
    }

    const delims = if (nested) DELIM_SEMICOLON.bitor(DELIM_CURLY_BRACKET_BLOCK) else DELIM_CURLY_BRACKET_BLOCK;
    input.reset(st);
    let sub = input.enterDelimited(delims);
    let prelude_res = parser.parseQualifiedPrelude(*sub);
    if (prelude_res.is_ok) {
        const ex = sub.expectExhausted();
        if (!ex.is_ok) {
            prelude_res = PreludeResult.err(ParseError.fromBasic(ex.err_val));
        }
    }
    input.finishDelimited(delims, sub.at_start_of);

    const brace_res = input.expectCurlyBracketBlock();
    if (!brace_res.is_ok) {
        return RuleItemResult.err(ParseError.fromBasic(brace_res.err_val), "");
    }
    if (!prelude_res.is_ok) {
        return RuleItemResult.err(prelude_res.err_val, "");
    }

    if (nested_opt := input.enterNestedBlock()) {
        let nested_p = nested_opt;
        let block_res = parser.parseQualifiedBlock(prelude_res.ok_val, start, *nested_p);
        if (block_res.is_ok) {
            const ex = nested_p.expectExhausted();
            if (!ex.is_ok) {
                block_res = RuleItemResult.err(ParseError.fromBasic(ex.err_val), "");
            }
        }
        if (bt := nested_p.at_start_of) {
            consumeUntilEndOfBlock(bt, *nested_p.input.tokenizer);
        }
        consumeUntilEndOfBlock(BlockType.CurlyBracket, *input.input.tokenizer);
        return block_res;
    }

    return RuleItemResult.err(input.newError(BasicParseErrorKind.qualifiedRuleInvalid()), "");
}
