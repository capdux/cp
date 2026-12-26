// Source: 1:1 port from vendor/taffy/src/{util/parse.rs, style/alignment.rs, style/available_space.rs, style/dimension.rs, style/flex.rs, style/grid.rs, style/mod.rs} | Synced: 2026-12-04
// Helpers and full CSS value parsers for @cap/taffy style types.
//
// Helpers for parsing style types from strings

import { AvailableSpace } from "./geometry.cp";
import { CompactLength } from "./compact_length.cp";
import {
    Display,
    Position,
    BoxSizing,
    Overflow,
    Direction,
    WritingMode,
    Contain,
    TextAlign,
    Float,
    Clear,
    BoxGenerationMode,
    Dimension,
    LengthPercentage,
    LengthPercentageAuto,
    FlexDirection,
    FlexWrap,
    AlignItems,
    AlignSelf,
    AlignContent,
    JustifyContent,
    GridAutoFlow,
    GridPlacement,
    TrackSizingFunction,
    TrackSizingKind,
    NamedGridLine,
} from "./style.cp";

// ============================================================================
// 1. Parse Errors & Core CSS Lexer / Parser (from vendor/taffy/src/util/parse.rs)
// ============================================================================

/// Error type for parsing a type from a CSS token stream (`CssParser`).
pub error CssParseError {
    /// Encountered an unexpected token or keyword.
    UnexpectedToken,
    /// Reached end of input while expecting another token.
    EndOfInput,
    /// Expected a CSS identifier token (`<ident-token>`).
    ExpectedIdent,
    /// Expected a CSS numeric token (`<number-token>`).
    ExpectedNumber,
    /// Expected a CSS integer token (`<integer>`).
    ExpectedInteger,
    /// Expected a CSS dimension token (`<dimension-token>`).
    ExpectedDimension,
    /// Expected a CSS percentage token (`<percentage-token>`).
    ExpectedPercentage,
    /// Expected a comma token (`,`).
    ExpectedComma,
    /// Expected a parenthesized block (`(...)`).
    ExpectedParenBlock,
    /// Expected a square-bracketed block (`[...]`).
    ExpectedBracketBlock,
    /// Encountered an unclosed `(`, `[`, or CSS comment `/*`.
    UnclosedBlock,
    /// Trailing unconsumed tokens remained after parsing a complete CSS value.
    TrailingTokens,
    /// Token syntax was valid, but its semantic value was out of range or disallowed.
    InvalidValue,
    /// Fixed-capacity track or named-line buffer exceeded its maximum capacity.
    CapacityExceeded,
}

/// Error type for parsing a style value from a CSS string, preserving error kind and byte offset.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseError {
    /// The underlying parse error kind.
    kind: CssParseError = CssParseError.UnexpectedToken;
    /// Byte offset in the input string where parsing failed.
    offset: usize = 0;
    /// Human-readable diagnostic message.
    message: string = "unexpected CSS token";

    /// Create a `ParseError` from a `CssParseError` kind and byte position.
    static fn fromKind(kind: CssParseError, offset: usize): ParseError {
        return ParseError{
            kind: kind,
            offset: offset,
            message: cssParseErrorMessage(kind),
        };
    }
}

/// Map a `CssParseError` to a concise diagnostic string.
pub fn cssParseErrorMessage(kind: CssParseError): string {
    if (kind == CssParseError.EndOfInput) {
        return "unexpected end of CSS input";
    }
    if (kind == CssParseError.ExpectedIdent) {
        return "expected CSS identifier";
    }
    if (kind == CssParseError.ExpectedNumber) {
        return "expected CSS number";
    }
    if (kind == CssParseError.ExpectedInteger) {
        return "expected CSS integer";
    }
    if (kind == CssParseError.ExpectedDimension) {
        return "expected CSS dimension";
    }
    if (kind == CssParseError.ExpectedPercentage) {
        return "expected CSS percentage";
    }
    if (kind == CssParseError.ExpectedComma) {
        return "expected ','";
    }
    if (kind == CssParseError.ExpectedParenBlock) {
        return "expected '(...)' block";
    }
    if (kind == CssParseError.ExpectedBracketBlock) {
        return "expected '[...]' block";
    }
    if (kind == CssParseError.UnclosedBlock) {
        return "unclosed CSS block or comment";
    }
    if (kind == CssParseError.TrailingTokens) {
        return "unexpected trailing CSS tokens";
    }
    if (kind == CssParseError.InvalidValue) {
        return "invalid CSS value";
    }
    if (kind == CssParseError.CapacityExceeded) {
        return "grid track list capacity exceeded";
    }
    return "unexpected CSS token";
}

/// A parsed CSS `<dimension-token>` consisting of a numeric value and unit identifier.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CssDimensionToken {
    /// Numeric magnitude of the dimension (e.g. `10.0` for `10px`).
    value: f32 = 0.0;
    /// Unit identifier slice into the original input (e.g. `"px"`, `"fr"`).
    unit: string = "";
}

/// Saved parser cursor position for speculative `tryParse` backtracking.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CssParserState {
    pos: usize = 0;
}

/// ASCII case-insensitive equality check (equivalent to `cssparser::match_ignore_ascii_case!`).
pub fn asciiEqIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') {
            ca = ca + 32;
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = cb + 32;
        }
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

fn isCssWhitespace(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == 0x0C;
}

fn isAsciiDigit(ch: u8): bool {
    return ch >= '0' && ch <= '9';
}

fn isIdentStartByte(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' || ch >= 0x80;
}

fn isIdentContinueByte(ch: u8): bool {
    return isIdentStartByte(ch) || isAsciiDigit(ch) || ch == '-';
}

/// Lightweight zero-allocation CSS value tokenizer and parser modeled after `cssparser::Parser`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CssParser {
    /// Full CSS input string slice.
    input: string = "";
    /// Current byte cursor offset inside `input`.
    pos: usize = 0;

    /// Create a new `CssParser` positioned at the beginning of `input`.
    static fn init(input: string): CssParser {
        return CssParser{ input: input, pos: 0 };
    }

    /// Save the current parser position for backtracking.
    fn save(): CssParserState {
        return CssParserState{ pos: _.pos };
    }

    /// Restore a previously saved parser position.
    fn restore(*_, state: CssParserState) {
        _.pos = state.pos;
    }

    /// Return the unconsumed remainder of the input string.
    fn remaining(): string {
        if (_.pos >= _.input.len) {
            return "";
        }
        return _.input[_.pos.._.input.len];
    }

    /// Skip CSS ASCII whitespace and `/* ... */` comments.
    fn skipWhitespace(*_) {
        while (_.pos < _.input.len) {
            const ch = _.input[_.pos];
            if (isCssWhitespace(ch)) {
                _.pos += 1;
                continue;
            }
            if (ch == '/' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == '*') {
                _.pos += 2;
                while (_.pos + 1 < _.input.len) {
                    if (_.input[_.pos] == '*' && _.input[_.pos + 1] == '/') {
                        _.pos += 2;
                        break;
                    }
                    _.pos += 1;
                }
                continue;
            }
            break;
        }
    }

    /// Return true if no non-whitespace tokens remain in the input.
    fn isExhausted(*_): bool {
        _.skipWhitespace();
        return _.pos >= _.input.len;
    }

    /// Ensure the entire input has been consumed; returns `TrailingTokens` otherwise.
    fn expectExhausted(*_): void ! CssParseError {
        if (!_.isExhausted()) {
            return CssParseError.TrailingTokens;
        }
    }

    /// Peek at the next non-whitespace byte without consuming it, or `null` at EOF.
    fn peekByte(*_): u8? {
        _.skipWhitespace();
        if (_.pos >= _.input.len) {
            return null;
        }
        return _.input[_.pos];
    }

    /// Parse a CSS `<ident-token>` (e.g. `flex`, `wrap-reverse`, `-webkit-left`, `--line`).
    /// Does not consume a function token (`ident(`).
    fn expectIdent(*_): string ! CssParseError {
        _.skipWhitespace();
        if (_.pos >= _.input.len) {
            return CssParseError.EndOfInput;
        }
        const start = _.pos;
        const first = _.input[_.pos];
        if (first == '-') {
            if (_.pos + 1 >= _.input.len) {
                return CssParseError.ExpectedIdent;
            }
            const second = _.input[_.pos + 1];
            if (second == '-') {
                _.pos += 2;
            } else if (isIdentStartByte(second)) {
                _.pos += 2;
            } else {
                return CssParseError.ExpectedIdent;
            }
        } else if (isIdentStartByte(first)) {
            _.pos += 1;
        } else {
            return CssParseError.ExpectedIdent;
        }

        while (_.pos < _.input.len && isIdentContinueByte(_.input[_.pos])) {
            _.pos += 1;
        }

        // If immediately followed by '(', this is a `<function-token>`, not a bare `<ident-token>`.
        if (_.pos < _.input.len && _.input[_.pos] == '(') {
            _.pos = start;
            return CssParseError.ExpectedIdent;
        }

        return _.input[start.._.pos];
    }

    /// Scan the raw numeric lexeme at the current cursor (assuming whitespace already skipped).
    /// Returns the end byte offset of the numeric token, or an error if not a valid CSS number.
    fn scanNumberEnd(*_): usize ! CssParseError {
        const start = _.pos;
        let p = start;
        if (p >= _.input.len) {
            return CssParseError.EndOfInput;
        }
        if (_.input[p] == '+' || _.input[p] == '-') {
            p += 1;
        }
        let has_digits = false;
        while (p < _.input.len && isAsciiDigit(_.input[p])) {
            has_digits = true;
            p += 1;
        }
        if (p < _.input.len && _.input[p] == '.') {
            if (p + 1 < _.input.len && isAsciiDigit(_.input[p + 1])) {
                p += 1;
                while (p < _.input.len && isAsciiDigit(_.input[p])) {
                    has_digits = true;
                    p += 1;
                }
            }
        }
        if (!has_digits) {
            return CssParseError.ExpectedNumber;
        }
        if (p < _.input.len && (_.input[p] == 'e' || _.input[p] == 'E')) {
            let exp_p = p + 1;
            if (exp_p < _.input.len && (_.input[exp_p] == '+' || _.input[exp_p] == '-')) {
                exp_p += 1;
            }
            let has_exp_digits = false;
            while (exp_p < _.input.len && isAsciiDigit(_.input[exp_p])) {
                has_exp_digits = true;
                exp_p += 1;
            }
            if (has_exp_digits) {
                p = exp_p;
            }
        }
        return p;
    }

    /// Parse a CSS `<number-token>` (not immediately followed by `%` or a unit identifier).
    fn expectNumber(*_): f32 ! CssParseError {
        _.skipWhitespace();
        const start = _.pos;
        const end = _.scanNumberEnd()?;
        if (end < _.input.len) {
            const next_ch = _.input[end];
            if (next_ch == '%' || isIdentStartByte(next_ch)) {
                return CssParseError.ExpectedNumber;
            }
            if (next_ch == '-' && end + 1 < _.input.len && (isIdentStartByte(_.input[end + 1]) || _.input[end + 1] == '-')) {
                return CssParseError.ExpectedNumber;
            }
        }
        const slice = _.input[start..end];
        const parsed = std.fmt.parseFloat(f32, slice) catch {
            return CssParseError.ExpectedNumber;
        };
        _.pos = end;
        return parsed;
    }

    /// Parse a CSS `<integer>` token (optional sign + ASCII digits, no fractional/exponent part).
    fn expectInteger(*_): i32 ! CssParseError {
        _.skipWhitespace();
        if (_.pos >= _.input.len) {
            return CssParseError.EndOfInput;
        }
        const start = _.pos;
        let p = start;
        if (_.input[p] == '+' || _.input[p] == '-') {
            p += 1;
        }
        let has_digits = false;
        while (p < _.input.len && isAsciiDigit(_.input[p])) {
            has_digits = true;
            p += 1;
        }
        if (!has_digits) {
            return CssParseError.ExpectedInteger;
        }
        if (p < _.input.len) {
            const next_ch = _.input[p];
            if (next_ch == '.' || next_ch == 'e' || next_ch == 'E' || next_ch == '%' || isIdentStartByte(next_ch)) {
                return CssParseError.ExpectedInteger;
            }
            if (next_ch == '-' && p + 1 < _.input.len && (isIdentStartByte(_.input[p + 1]) || _.input[p + 1] == '-')) {
                return CssParseError.ExpectedInteger;
            }
        }
        const slice = _.input[start..p];
        const parsed = std.fmt.parseInt(i32, slice, 10) catch {
            return CssParseError.ExpectedInteger;
        };
        _.pos = p;
        return parsed;
    }

    /// Parse a CSS `<dimension-token>` (`<number><ident>`, e.g. `10px`, `1.5fr`).
    fn expectDimension(*_): CssDimensionToken ! CssParseError {
        _.skipWhitespace();
        const start = _.pos;
        const num_end = _.scanNumberEnd() catch {
            return CssParseError.ExpectedDimension;
        };
        if (num_end >= _.input.len) {
            return CssParseError.ExpectedDimension;
        }
        let unit_end = num_end;
        const unit0 = _.input[unit_end];
        if (unit0 == '-') {
            if (unit_end + 1 >= _.input.len) {
                return CssParseError.ExpectedDimension;
            }
            const unit1 = _.input[unit_end + 1];
            if (unit1 == '-' || isIdentStartByte(unit1)) {
                unit_end += 2;
            } else {
                return CssParseError.ExpectedDimension;
            }
        } else if (isIdentStartByte(unit0)) {
            unit_end += 1;
        } else {
            return CssParseError.ExpectedDimension;
        }
        while (unit_end < _.input.len && isIdentContinueByte(_.input[unit_end])) {
            unit_end += 1;
        }
        const num_slice = _.input[start..num_end];
        const val = std.fmt.parseFloat(f32, num_slice) catch {
            return CssParseError.ExpectedDimension;
        };
        const unit_slice = _.input[num_end..unit_end];
        _.pos = unit_end;
        return CssDimensionToken{ value: val, unit: unit_slice };
    }

    /// Parse a CSS `<percentage-token>` (`<number>%`) and return its unit value in `[0.0, 1.0]`
    /// (e.g. `"50%"` -> `0.5`), matching `cssparser::Token::Percentage::unit_value`.
    fn expectPercentage(*_): f32 ! CssParseError {
        _.skipWhitespace();
        const start = _.pos;
        const num_end = _.scanNumberEnd() catch {
            return CssParseError.ExpectedPercentage;
        };
        if (num_end >= _.input.len || _.input[num_end] != '%') {
            return CssParseError.ExpectedPercentage;
        }
        const num_slice = _.input[start..num_end];
        const val = std.fmt.parseFloat(f32, num_slice) catch {
            return CssParseError.ExpectedPercentage;
        };
        _.pos = num_end + 1;
        return val / 100.0;
    }

    /// Expect and consume a single comma token (`,`).
    fn expectComma(*_): void ! CssParseError {
        _.skipWhitespace();
        if (_.pos >= _.input.len) {
            return CssParseError.EndOfInput;
        }
        if (_.input[_.pos] != ',') {
            return CssParseError.ExpectedComma;
        }
        _.pos += 1;
    }

    /// Expect and consume a parenthesized block `(...)`, returning the inner substring.
    /// Supports nested parentheses.
    fn expectParenBlock(*_): string ! CssParseError {
        _.skipWhitespace();
        if (_.pos >= _.input.len) {
            return CssParseError.EndOfInput;
        }
        if (_.input[_.pos] != '(') {
            return CssParseError.ExpectedParenBlock;
        }
        const inner_start = _.pos + 1;
        let p = inner_start;
        let depth: usize = 1;
        while (p < _.input.len) {
            const ch = _.input[p];
            if (ch == '(') {
                depth += 1;
            } else if (ch == ')') {
                depth -= 1;
                if (depth == 0) {
                    const inner = _.input[inner_start..p];
                    _.pos = p + 1;
                    return inner;
                }
            }
            p += 1;
        }
        return CssParseError.UnclosedBlock;
    }

    /// Expect and consume a square-bracketed block `[...]`, returning the inner substring.
    /// Used for CSS Grid named line lists (e.g. `[header-start main-start]`).
    fn expectSquareBracketBlock(*_): string ! CssParseError {
        _.skipWhitespace();
        if (_.pos >= _.input.len) {
            return CssParseError.EndOfInput;
        }
        if (_.input[_.pos] != '[') {
            return CssParseError.ExpectedBracketBlock;
        }
        const inner_start = _.pos + 1;
        let p = inner_start;
        let depth: usize = 1;
        while (p < _.input.len) {
            const ch = _.input[p];
            if (ch == '[') {
                depth += 1;
            } else if (ch == ']') {
                depth -= 1;
                if (depth == 0) {
                    const inner = _.input[inner_start..p];
                    _.pos = p + 1;
                    return inner;
                }
            }
            p += 1;
        }
        return CssParseError.UnclosedBlock;
    }

    /// Expect and consume a CSS `<function-token>` whose name matches `expected_name`
    /// ASCII case-insensitively, returning the inner substring inside `(...)`.
    fn expectFunction(*_, expected_name: string): string ! CssParseError {
        _.skipWhitespace();
        const saved = _.save();
        if (_.pos >= _.input.len) {
            return CssParseError.EndOfInput;
        }
        const start = _.pos;
        const first = _.input[_.pos];
        if (first == '-') {
            if (_.pos + 1 >= _.input.len) {
                return CssParseError.UnexpectedToken;
            }
            const second = _.input[_.pos + 1];
            if (second == '-' || isIdentStartByte(second)) {
                _.pos += 2;
            } else {
                return CssParseError.UnexpectedToken;
            }
        } else if (isIdentStartByte(first)) {
            _.pos += 1;
        } else {
            return CssParseError.UnexpectedToken;
        }

        while (_.pos < _.input.len && isIdentContinueByte(_.input[_.pos])) {
            _.pos += 1;
        }

        const fn_name = _.input[start.._.pos];
        if (_.pos >= _.input.len || _.input[_.pos] != '(' || !asciiEqIgnoreCase(fn_name, expected_name)) {
            _.restore(saved);
            return CssParseError.UnexpectedToken;
        }

        const inner = _.expectParenBlock() catch |e| {
            _.restore(saved);
            return e;
        };
        return inner;
    }
}

// ============================================================================
// 2. Core Layout Enum & Bitflag Parsers (from vendor/taffy/src/style/{mod,block,float}.rs)
// ============================================================================

/// Parse a CSS `display` keyword from a `CssParser`.
///
/// Supports `"none"`, `"flex"`, `"grid"`, `"block"`, `"flow-root"` (mapped to `Display.Block`),
/// and CSS Table display keywords (`"table"`, `"table-row"`, `"table-cell"`, `"table-row-group"`,
/// `"table-header-group"`, `"table-footer-group"`, `"table-caption"`).
pub fn parseDisplayFromParser(parser: *CssParser): Display ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "none")) {
        return .None;
    }
    if (asciiEqIgnoreCase(ident, "flex")) {
        return .Flex;
    }
    if (asciiEqIgnoreCase(ident, "grid")) {
        return .Grid;
    }
    if (asciiEqIgnoreCase(ident, "block") || asciiEqIgnoreCase(ident, "flow-root")) {
        return .Block;
    }
    if (asciiEqIgnoreCase(ident, "table")) {
        return .Table;
    }
    if (asciiEqIgnoreCase(ident, "table-row")) {
        return .TableRow;
    }
    if (asciiEqIgnoreCase(ident, "table-cell")) {
        return .TableCell;
    }
    if (asciiEqIgnoreCase(ident, "table-row-group")) {
        return .TableRowGroup;
    }
    if (asciiEqIgnoreCase(ident, "table-header-group")) {
        return .TableHeaderGroup;
    }
    if (asciiEqIgnoreCase(ident, "table-footer-group")) {
        return .TableFooterGroup;
    }
    if (asciiEqIgnoreCase(ident, "table-caption")) {
        return .TableCaption;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `display` string completely, ensuring the entire input is consumed.
pub fn parseDisplay(input: string): Display ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseDisplayFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `position` keyword from a `CssParser`.
///
/// Supports `"static"`, `"relative"`, `"absolute"`, `"fixed"`, and `"sticky"`.
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/position>.
pub fn parsePositionFromParser(parser: *CssParser): Position ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "static")) {
        return .Static;
    }
    if (asciiEqIgnoreCase(ident, "relative")) {
        return .Relative;
    }
    if (asciiEqIgnoreCase(ident, "absolute")) {
        return .Absolute;
    }
    if (asciiEqIgnoreCase(ident, "fixed")) {
        return .Fixed;
    }
    if (asciiEqIgnoreCase(ident, "sticky")) {
        return .Sticky;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `position` string completely, ensuring the entire input is consumed.
pub fn parsePosition(input: string): Position ! CssParseError {
    let parser = CssParser.init(input);
    const val = parsePositionFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `box-sizing` keyword from a `CssParser`.
///
/// Supports `"border-box"` and `"content-box"`.
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/box-sizing>.
pub fn parseBoxSizingFromParser(parser: *CssParser): BoxSizing ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "border-box")) {
        return .BorderBox;
    }
    if (asciiEqIgnoreCase(ident, "content-box")) {
        return .ContentBox;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `box-sizing` string completely, ensuring the entire input is consumed.
pub fn parseBoxSizing(input: string): BoxSizing ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseBoxSizingFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `overflow` keyword from a `CssParser`.
///
/// Supports `"visible"`, `"hidden"`, `"clip"`, and `"scroll"`.
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/overflow>.
pub fn parseOverflowFromParser(parser: *CssParser): Overflow ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "visible")) {
        return .Visible;
    }
    if (asciiEqIgnoreCase(ident, "hidden")) {
        return .Hidden;
    }
    if (asciiEqIgnoreCase(ident, "clip")) {
        return .Clip;
    }
    if (asciiEqIgnoreCase(ident, "scroll")) {
        return .Scroll;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `overflow` string completely, ensuring the entire input is consumed.
pub fn parseOverflow(input: string): Overflow ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseOverflowFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `direction` keyword from a `CssParser`.
///
/// Sets the direction of text, table and grid columns, and horizontal overflow (`"ltr"` | `"rtl"`).
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties/direction>.
pub fn parseDirectionFromParser(parser: *CssParser): Direction ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "ltr")) {
        return .Ltr;
    }
    if (asciiEqIgnoreCase(ident, "rtl")) {
        return .Rtl;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `direction` string completely, ensuring the entire input is consumed.
pub fn parseDirection(input: string): Direction ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseDirectionFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `writing-mode` keyword from a `CssParser`.
/// Supports `"horizontal-tb"`, `"vertical-lr"`, and `"vertical-rl"`.
pub fn parseWritingModeFromParser(parser: *CssParser): WritingMode ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "horizontal-tb")) {
        return .HorizontalTb;
    }
    if (asciiEqIgnoreCase(ident, "vertical-lr")) {
        return .VerticalLr;
    }
    if (asciiEqIgnoreCase(ident, "vertical-rl")) {
        return .VerticalRl;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `writing-mode` string completely, ensuring the entire input is consumed.
pub fn parseWritingMode(input: string): WritingMode ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseWritingModeFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Returns true if a CSS `grid-template-columns` / `grid-template-rows` value starts with the `subgrid` keyword.
pub fn isSubgridTemplate(input: string): bool {
    let i: usize = 0;
    while (i < input.len && (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n')) : (i += 1) {}
    if (i + 7 > input.len) {
        return false;
    }
    if (!asciiEqIgnoreCase(input[i .. i + 7], "subgrid")) {
        return false;
    }
    i += 7;
    if (i < input.len) {
        const next = input[i];
        if (!(next == ' ' || next == '\t' || next == '\r' || next == '\n' || next == '[')) {
            return false;
        }
    }
    // CSS Grid L2 §2: After `subgrid`, only `<line-name-list>` (`[...]` and `repeat(N | auto-fill, [...]...)`)
    // is valid. Stray track sizing tokens (e.g. `subgrid [a][a] 30px`) invalidate the declaration.
    let seen_autofill = false;
    while (i < input.len) {
        while (i < input.len && (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n')) : (i += 1) {}
        if (i >= input.len) break;
        if (input[i] == '[') {
            i += 1;
            while (i < input.len && input[i] != ']') : (i += 1) {}
            if (i >= input.len) return false;
            i += 1;
        } else if (i + 7 <= input.len && asciiEqIgnoreCase(input[i .. i + 7], "repeat(")) {
            const open_idx = i + 6;
            let depth_p: u32 = 1;
            let j = open_idx + 1;
            while (j < input.len && depth_p > 0) : (j += 1) {
                if (input[j] == '(') depth_p += 1
                else if (input[j] == ')') depth_p -= 1;
            }
            if (depth_p != 0) return false;
            const close_idx = j - 1;
            const args = input[open_idx + 1 .. close_idx];
            const comma_idx = std.mem.indexOfScalar(u8, args, ',') orelse return false;
            let cs: usize = 0;
            let ce: usize = comma_idx;
            while (cs < ce && (args[cs] == ' ' || args[cs] == '\t' || args[cs] == '\r' || args[cs] == '\n')) : (cs += 1) {}
            while (ce > cs && (args[ce - 1] == ' ' || args[ce - 1] == '\t' || args[ce - 1] == '\r' || args[ce - 1] == '\n')) : (ce -= 1) {}
            const cnt_tok = args[cs..ce];
            if (asciiEqIgnoreCase(cnt_tok, "auto-fill")) {
                if (seen_autofill) return false;
                seen_autofill = true;
            } else {
                const rep_n = std.fmt.parseInt(usize, cnt_tok, 10) catch return false;
                if (rep_n == 0) return false;
            }
            // Validate repeat body contains at least one `[...]` and NO track-sizing tokens
            const body = args[comma_idx + 1 ..];
            let bi: usize = 0;
            let grp_cnt: usize = 0;
            while (bi < body.len) {
                while (bi < body.len && (body[bi] == ' ' || body[bi] == '\t' || body[bi] == '\r' || body[bi] == '\n')) : (bi += 1) {}
                if (bi >= body.len) break;
                if (body[bi] != '[') return false;
                bi += 1;
                while (bi < body.len && body[bi] != ']') : (bi += 1) {}
                if (bi >= body.len) return false;
                bi += 1;
                grp_cnt += 1;
            }
            if (grp_cnt == 0) return false;
            i = close_idx + 1;
        } else {
            return false;
        }
    }
    return true;
}

/// Returns the `<line-name-list>` slice following the `subgrid` keyword (empty if none).
pub fn subgridLineNamesAfterKeyword(input: string): string {
    let i: usize = 0;
    while (i < input.len && (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n')) : (i += 1) {}
    if (!isSubgridTemplate(input[i..])) {
        return "";
    }
    i += 7;
    while (i < input.len && (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n')) : (i += 1) {}
    let end = input.len;
    while (end > i && (input[end - 1] == ' ' || input[end - 1] == '\t' || input[end - 1] == '\r' || input[end - 1] == '\n')) : (end -= 1) {}
    return input[i..end];
}

/// Parse the layout-affecting parts of the CSS `contain` property from a `CssParser`.
///
/// - Single-keyword values `"none"`, `"content"`, and `"strict"` are only valid on their own.
/// - Individual keywords `"layout"`, `"paint"`, `"size"`, `"inline-size"`, and `"style"` may be
///   combined in any order without duplicates.
/// - `"style"` containment has no layout effect and is accepted so real CSS values round-trip.
///
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/contain>.
pub fn parseContainFromParser(parser: *CssParser): Contain ! CssParseError {
    const STYLE_SEEN_BIT: u8 = 1 << 6;
    let flags = Contain.none();
    let seen: u8 = 0;

    while (true) {
        const ident = parser.expectIdent()?;

        // Single-keyword values (only valid on their own)
        if (asciiEqIgnoreCase(ident, "none") || asciiEqIgnoreCase(ident, "content") || asciiEqIgnoreCase(ident, "strict")) {
            if (seen != 0 || !parser.isExhausted()) {
                return CssParseError.UnexpectedToken;
            }
            if (asciiEqIgnoreCase(ident, "content")) {
                return Contain.content();
            }
            if (asciiEqIgnoreCase(ident, "strict")) {
                return Contain.strict();
            }
            return Contain.none();
        }

        let flag = Contain.none();
        let seen_bit: u8 = 0;
        if (asciiEqIgnoreCase(ident, "layout")) {
            flag = Contain.layout();
            seen_bit = Contain.LAYOUT;
        } else if (asciiEqIgnoreCase(ident, "paint")) {
            flag = Contain.paint();
            seen_bit = Contain.PAINT;
        } else if (asciiEqIgnoreCase(ident, "size")) {
            flag = Contain.size();
            seen_bit = Contain.SIZE;
        } else if (asciiEqIgnoreCase(ident, "inline-size")) {
            flag = Contain.inlineSize();
            seen_bit = Contain.INLINE_SIZE;
        } else if (asciiEqIgnoreCase(ident, "style")) {
            // `style` containment has no layout effect: accept and ignore it so that real
            // CSS values round-trip.
            flag = Contain.none();
            seen_bit = STYLE_SEEN_BIT;
        } else {
            return CssParseError.UnexpectedToken;
        }

        // Reject duplicate keywords
        if ((seen & seen_bit) != 0) {
            return CssParseError.UnexpectedToken;
        }
        seen |= seen_bit;
        flags = flags.unionWith(flag);

        if (parser.isExhausted()) {
            return flags;
        }
    }
}

/// Parse a CSS `contain` string completely, ensuring the entire input is consumed.
pub fn parseContain(input: string): Contain ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseContainFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `text-align` legacy block alignment keyword from a `CssParser`.
///
/// Supports `"auto"`, `"-webkit-left"` / `"-moz-left"`, `"-webkit-right"` / `"-moz-right"`,
/// and `"-webkit-center"` / `"-moz-center"`.
pub fn parseTextAlignFromParser(parser: *CssParser): TextAlign ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "auto")) {
        return .Auto;
    }
    if (asciiEqIgnoreCase(ident, "-webkit-left") || asciiEqIgnoreCase(ident, "-moz-left")) {
        return .LegacyLeft;
    }
    if (asciiEqIgnoreCase(ident, "-webkit-right") || asciiEqIgnoreCase(ident, "-moz-right")) {
        return .LegacyRight;
    }
    if (asciiEqIgnoreCase(ident, "-webkit-center") || asciiEqIgnoreCase(ident, "-moz-center")) {
        return .LegacyCenter;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `text-align` string completely, ensuring the entire input is consumed.
pub fn parseTextAlign(input: string): TextAlign ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseTextAlignFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `float` keyword from a `CssParser`.
///
/// Floats a box to the left or right (`"left"`, `"right"`, `"none"`).
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/float>.
pub fn parseFloatFromParser(parser: *CssParser): Float ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "left")) {
        return .Left;
    }
    if (asciiEqIgnoreCase(ident, "right")) {
        return .Right;
    }
    if (asciiEqIgnoreCase(ident, "none")) {
        return .None;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `float` string completely, ensuring the entire input is consumed.
pub fn parseFloat(input: string): Float ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseFloatFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `clear` keyword from a `CssParser`.
///
/// Gives a box clearance below preceding floated boxes (`"left"`, `"right"`, `"both"`, `"none"`).
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/clear>.
pub fn parseClearFromParser(parser: *CssParser): Clear ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "left")) {
        return .Left;
    }
    if (asciiEqIgnoreCase(ident, "right")) {
        return .Right;
    }
    if (asciiEqIgnoreCase(ident, "both")) {
        return .Both;
    }
    if (asciiEqIgnoreCase(ident, "none")) {
        return .None;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `clear` string completely, ensuring the entire input is consumed.
pub fn parseClear(input: string): Clear ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseClearFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a `BoxGenerationMode` keyword from a `CssParser`.
///
/// An abstracted version of CSS `display` where `"none"` generates no boxes and `"normal"`
/// generates a box normally. See <https://www.w3.org/TR/css-display-3/#box-generation>.
pub fn parseBoxGenerationModeFromParser(parser: *CssParser): BoxGenerationMode ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "normal")) {
        return .Normal;
    }
    if (asciiEqIgnoreCase(ident, "none")) {
        return .None;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a `BoxGenerationMode` string completely, ensuring the entire input is consumed.
pub fn parseBoxGenerationMode(input: string): BoxGenerationMode ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseBoxGenerationModeFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

// ============================================================================
// 3. Dimension, LengthPercentage, LengthPercentageAuto & AvailableSpace
//    (from vendor/taffy/src/style/{dimension.rs, available_space.rs})
// ============================================================================

/// Parse a CSS `<length-percentage>` from a `CssParser`.
///
/// Supports `<percentage>` (normalized to `[0.0, 1.0]`), `<length>` in `px`, and unitless `0`.
pub fn parseLengthPercentageFromParser(parser: *CssParser): LengthPercentage ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    if (pct := parser.expectPercentage() catch null) {
        return LengthPercentage.percent(pct);
    }
    parser.restore(saved);

    if (dim := parser.expectDimension() catch null) {
        if (asciiEqIgnoreCase(dim.unit, "px")) {
            return LengthPercentage.length(dim.value);
        }
        parser.restore(saved);
        return CssParseError.UnexpectedToken;
    }
    parser.restore(saved);

    if (num := parser.expectNumber() catch null) {
        if (num == 0.0) {
            return LengthPercentage.zero();
        }
        parser.restore(saved);
        return CssParseError.UnexpectedToken;
    }
    parser.restore(saved);

    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `<length-percentage>` string completely, ensuring the entire input is consumed.
pub fn parseLengthPercentage(input: string): LengthPercentage ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseLengthPercentageFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `<length-percentage> | auto` from a `CssParser`.
///
/// Supports `<percentage>`, `<length>` in `px`, unitless `0`, and `"auto"`.
pub fn parseLengthPercentageAutoFromParser(parser: *CssParser): LengthPercentageAuto ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    if (lp := parseLengthPercentageFromParser(parser) catch null) {
        if (lp.kind == .Percent) {
            return LengthPercentageAuto.percent(lp.value);
        }
        return LengthPercentageAuto.length(lp.value);
    }
    parser.restore(saved);

    if (ident := parser.expectIdent() catch null) {
        if (asciiEqIgnoreCase(ident, "auto")) {
            return LengthPercentageAuto.auto();
        }
    }
    parser.restore(saved);
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `<length-percentage> | auto` string completely, ensuring the entire input is consumed.
pub fn parseLengthPercentageAuto(input: string): LengthPercentageAuto ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseLengthPercentageAutoFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a full CSS `Dimension` into a tagged `CompactLength` from a `CssParser`.
///
/// Supports:
/// - `<percentage>` (normalized to `[0.0, 1.0]`)
/// - `<length>` in `px` or unitless `0`
/// - `"auto"`, `"min-content"`, `"max-content"`, `"fit-content"`, `"stretch"`, `"content"`
/// - `"fit-content(<px> | <%> | 0)"`
pub fn parseDimensionCompactFromParser(parser: *CssParser): CompactLength ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    if (lp := parseLengthPercentageFromParser(parser) catch null) {
        if (lp.kind == .Percent) {
            return CompactLength.percent(lp.value);
        }
        return CompactLength.length(lp.value);
    }
    parser.restore(saved);

    if (inner := parser.expectFunction("fit-content") catch null) {
        let inner_parser = CssParser.init(inner);
        const limit = parseLengthPercentageFromParser(&inner_parser)?;
        inner_parser.expectExhausted()?;
        return CompactLength.fitContent(limit);
    }
    parser.restore(saved);

    if (ident := parser.expectIdent() catch null) {
        if (asciiEqIgnoreCase(ident, "auto")) {
            return CompactLength.auto();
        }
        if (asciiEqIgnoreCase(ident, "min-content")) {
            return CompactLength.minContent();
        }
        if (asciiEqIgnoreCase(ident, "max-content")) {
            return CompactLength.maxContent();
        }
        if (asciiEqIgnoreCase(ident, "fit-content")) {
            return CompactLength.fitContentKeyword();
        }
        if (asciiEqIgnoreCase(ident, "stretch")) {
            return CompactLength.stretch();
        }
        if (asciiEqIgnoreCase(ident, "content")) {
            return CompactLength.content();
        }
    }
    parser.restore(saved);
    return CssParseError.UnexpectedToken;
}

/// Parse a full CSS `Dimension` string into a `CompactLength`, ensuring the entire input is consumed.
pub fn parseDimensionCompact(input: string): CompactLength ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseDimensionCompactFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `Dimension` from a `CssParser`.
///
/// Supports `px`, `%`, `0`, `auto`, `min-content`, `max-content`, `fit-content`, `fit-content(...)`,
/// `stretch`, and `content`. Intrinsic sizing keywords validate cleanly and convert via
/// `CompactLength.toDimension()` (use `parseDimensionCompact` when intrinsic keyword tags are needed).
pub fn parseDimensionFromParser(parser: *CssParser): Dimension ! CssParseError {
    const compact = parseDimensionCompactFromParser(parser)?;
    return compact.toDimension();
}

/// Parse a CSS `Dimension` string completely, ensuring the entire input is consumed.
pub fn parseDimension(input: string): Dimension ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseDimensionFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse an `AvailableSpace` sizing constraint from a `CssParser`.
///
/// Supports:
/// - Non-negative `<number>` (e.g. `100`, `0`) -> `AvailableSpace.definite(v)`
/// - Non-negative `<dimension>` (e.g. `100px`) -> `AvailableSpace.definite(v)`
/// - `"max-content"` -> `AvailableSpace.maxContent()`
/// - `"min-content"` -> `AvailableSpace.minContent()`
///
/// See <https://www.w3.org/TR/css-sizing-3/#available>.
pub fn parseAvailableSpaceFromParser(parser: *CssParser): AvailableSpace ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    if (num := parser.expectNumber() catch null) {
        if (num >= 0.0) {
            return AvailableSpace.definite(num);
        }
        parser.restore(saved);
        return CssParseError.UnexpectedToken;
    }
    parser.restore(saved);

    if (dim := parser.expectDimension() catch null) {
        if (dim.value >= 0.0) {
            return AvailableSpace.definite(dim.value);
        }
        parser.restore(saved);
        return CssParseError.UnexpectedToken;
    }
    parser.restore(saved);

    if (ident := parser.expectIdent() catch null) {
        if (asciiEqIgnoreCase(ident, "max-content")) {
            return AvailableSpace.maxContent();
        }
        if (asciiEqIgnoreCase(ident, "min-content")) {
            return AvailableSpace.minContent();
        }
    }
    parser.restore(saved);
    return CssParseError.UnexpectedToken;
}

/// Parse an `AvailableSpace` string completely, ensuring the entire input is consumed.
pub fn parseAvailableSpace(input: string): AvailableSpace ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseAvailableSpaceFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

// ============================================================================
// 4. Flexbox Style Parsers (from vendor/taffy/src/style/flex.rs)
// ============================================================================

/// Parse a CSS `flex-direction` keyword from a `CssParser`.
///
/// Supports `"row"`, `"column"`, `"row-reverse"`, and `"column-reverse"`.
/// See <https://www.w3.org/TR/css-flexbox-1/#flex-direction-property>.
pub fn parseFlexDirectionFromParser(parser: *CssParser): FlexDirection ! CssParseError {
    const ident = parser.expectIdent()?;
    if (asciiEqIgnoreCase(ident, "row")) {
        return .Row;
    }
    if (asciiEqIgnoreCase(ident, "column")) {
        return .Column;
    }
    if (asciiEqIgnoreCase(ident, "row-reverse")) {
        return .RowReverse;
    }
    if (asciiEqIgnoreCase(ident, "column-reverse")) {
        return .ColumnReverse;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `flex-direction` string completely, ensuring the entire input is consumed.
pub fn parseFlexDirection(input: string): FlexDirection ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseFlexDirectionFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `flex-wrap` property value from a `CssParser`.
///
/// Supports standard CSS Flexbox Level 1 values (`"nowrap"`, `"wrap"`, `"wrap-reverse"`) as well as
/// CSS Flexbox Level 2 balance wrapping (`"balance"`, `"balance-reverse"`, `"wrap balance"`,
/// `"balance wrap"`, `"wrap-reverse balance"`, `"balance wrap-reverse"`).
///
/// Rejects duplicate keywords and rejects combining `"nowrap"` with any other keyword.
pub fn parseFlexWrapFromParser(parser: *CssParser): FlexWrap ! CssParseError {
    let wrap: FlexWrap? = null;
    let balance = false;
    let is_first = true;

    while (true) {
        let ident: string = "";
        if (is_first) {
            ident = parser.expectIdent()?;
        } else {
            const saved = parser.save();
            if (next_id := parser.expectIdent() catch null) {
                ident = next_id;
            } else {
                parser.restore(saved);
                break;
            }
        }

        let is_valid = false;
        if (asciiEqIgnoreCase(ident, "nowrap")) {
            if (is_first) {
                return .NoWrap;
            }
            is_valid = false;
        } else if (asciiEqIgnoreCase(ident, "wrap")) {
            if (wrap == null) {
                wrap = .Wrap;
                is_valid = true;
            }
        } else if (asciiEqIgnoreCase(ident, "wrap-reverse")) {
            if (wrap == null) {
                wrap = .WrapReverse;
                is_valid = true;
            }
        } else if (asciiEqIgnoreCase(ident, "balance")) {
            if (!balance) {
                balance = true;
                is_valid = true;
            }
        } else if (asciiEqIgnoreCase(ident, "balance-reverse")) {
            if (is_first && wrap == null && !balance) {
                return .BalanceReverse;
            }
            is_valid = false;
        } else {
            is_valid = false;
        }

        if (!is_valid) {
            return CssParseError.UnexpectedToken;
        }
        is_first = false;
    }

    if (balance) {
        if (w := wrap) {
            if (w == .WrapReverse) {
                return .BalanceReverse;
            }
        }
        return .Balance;
    }

    if (w := wrap) {
        return w;
    }
    return .NoWrap;
}

/// Parse a CSS `flex-wrap` string completely, ensuring the entire input is consumed.
pub fn parseFlexWrap(input: string): FlexWrap ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseFlexWrapFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

// ============================================================================
// 5. Box Alignment Parsers with `safe` / `unsafe` Modifiers
//    (from vendor/taffy/src/style/alignment.rs)
// ============================================================================

/// Overflow-position modifier for CSS Box Alignment (`safe` / `unsafe`).
///
/// See <https://drafts.csswg.org/css-align-3/#overflow-values>.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseAlignmentSafety {
    /// No explicit overflow-position keyword was specified.
    Default,
    /// `safe`: falls back to `start` alignment when the item overflows the alignment container.
    Safe,
    /// `unsafe`: honours the alignment keyword regardless of overflow.
    Unsafe,
}

/// Parsed CSS `align-items` / `justify-items` value carrying its `ParseAlignmentSafety` modifier.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParsedAlignItems {
    /// Resolved `AlignItems` position keyword.
    keyword: AlignItems = .Stretch;
    /// Overflow-position modifier (`Default`, `Safe`, or `Unsafe`).
    safety: ParseAlignmentSafety = .Default;
    /// True if the parsed CSS keyword was `"normal"`.
    is_normal: bool = false;
    /// True if the parsed CSS keyword was `"self-start"`.
    is_self_start: bool = false;
    /// True if the parsed CSS keyword was `"self-end"`.
    is_self_end: bool = false;

    /// Returns `true` iff this value carries the `safe` overflow-position modifier.
    fn isSafe(): bool {
        return _.safety == .Safe;
    }
}

/// Parsed CSS `align-self` / `justify-self` value carrying its `ParseAlignmentSafety` modifier.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParsedAlignSelf {
    /// Resolved `AlignSelf` position keyword.
    keyword: AlignSelf = .Auto;
    /// Overflow-position modifier (`Default`, `Safe`, or `Unsafe`).
    safety: ParseAlignmentSafety = .Default;
    /// True if the parsed CSS keyword was `"normal"`.
    is_normal: bool = false;
    /// True if the parsed CSS keyword was `"self-start"`.
    is_self_start: bool = false;
    /// True if the parsed CSS keyword was `"self-end"`.
    is_self_end: bool = false;

    /// Returns `true` iff this value carries the `safe` overflow-position modifier.
    fn isSafe(): bool {
        return _.safety == .Safe;
    }
}

/// Parsed CSS `align-content` value carrying its `ParseAlignmentSafety` modifier.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParsedAlignContent {
    /// Resolved `AlignContent` position keyword.
    keyword: AlignContent = .Stretch;
    /// Overflow-position modifier (`Default`, `Safe`, or `Unsafe`).
    safety: ParseAlignmentSafety = .Default;
    /// True if the parsed CSS keyword was `"normal"`.
    is_normal: bool = false;

    /// Returns `true` iff this value carries the `safe` overflow-position modifier.
    fn isSafe(): bool {
        return _.safety == .Safe;
    }
}

/// Parsed CSS `justify-content` value carrying its `ParseAlignmentSafety` modifier.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParsedJustifyContent {
    /// Resolved `JustifyContent` position keyword.
    keyword: JustifyContent = .Stretch;
    /// Overflow-position modifier (`Default`, `Safe`, or `Unsafe`).
    safety: ParseAlignmentSafety = .Default;
    /// True if the parsed CSS keyword was `"normal"`.
    is_normal: bool = false;

    /// Returns `true` iff this value carries the `safe` overflow-position modifier.
    fn isSafe(): bool {
        return _.safety == .Safe;
    }
}

fn parseSafeAlignItemsKeyword(pos: string, safety: ParseAlignmentSafety): ParsedAlignItems ! CssParseError {
    if (asciiEqIgnoreCase(pos, "start")) {
        return ParsedAlignItems{ keyword: .Start, safety: safety };
    }
    if (asciiEqIgnoreCase(pos, "end")) {
        return ParsedAlignItems{ keyword: .End, safety: safety };
    }
    if (asciiEqIgnoreCase(pos, "flex-start")) {
        return ParsedAlignItems{ keyword: .FlexStart, safety: safety };
    }
    if (asciiEqIgnoreCase(pos, "flex-end")) {
        return ParsedAlignItems{ keyword: .FlexEnd, safety: safety };
    }
    if (asciiEqIgnoreCase(pos, "self-start")) {
        return ParsedAlignItems{ keyword: .Start, safety: safety, is_self_start: true };
    }
    if (asciiEqIgnoreCase(pos, "self-end")) {
        return ParsedAlignItems{ keyword: .End, safety: safety, is_self_end: true };
    }
    if (asciiEqIgnoreCase(pos, "center")) {
        return ParsedAlignItems{ keyword: .Center, safety: safety };
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `align-items` value with full `safe` / `unsafe` overflow-position modifier support
/// from a `CssParser`.
///
/// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/align-items)
pub fn parseAlignItemsWithSafetyFromParser(parser: *CssParser): ParsedAlignItems ! CssParseError {
    const first = parser.expectIdent()?;
    if (asciiEqIgnoreCase(first, "safe")) {
        const pos = parser.expectIdent()?;
        return parseSafeAlignItemsKeyword(pos, .Safe);
    }
    if (asciiEqIgnoreCase(first, "unsafe")) {
        const pos = parser.expectIdent()?;
        return parseSafeAlignItemsKeyword(pos, .Unsafe);
    }
    if (asciiEqIgnoreCase(first, "normal")) {
        return ParsedAlignItems{ keyword: .Stretch, safety: .Default, is_normal: true };
    }
    if (asciiEqIgnoreCase(first, "start")) {
        return ParsedAlignItems{ keyword: .Start, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "end")) {
        return ParsedAlignItems{ keyword: .End, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "flex-start")) {
        return ParsedAlignItems{ keyword: .FlexStart, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "flex-end")) {
        return ParsedAlignItems{ keyword: .FlexEnd, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "self-start")) {
        return ParsedAlignItems{ keyword: .Start, safety: .Default, is_self_start: true };
    }
    if (asciiEqIgnoreCase(first, "self-end")) {
        return ParsedAlignItems{ keyword: .End, safety: .Default, is_self_end: true };
    }
    if (asciiEqIgnoreCase(first, "center")) {
        return ParsedAlignItems{ keyword: .Center, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "first")) {
        const second = parser.expectIdent()?;
        if (asciiEqIgnoreCase(second, "baseline")) {
            return ParsedAlignItems{ keyword: .Baseline, safety: .Default };
        }
        return CssParseError.UnexpectedToken;
    }
    if (asciiEqIgnoreCase(first, "last")) {
        const second = parser.expectIdent()?;
        if (asciiEqIgnoreCase(second, "baseline")) {
            return ParsedAlignItems{ keyword: .LastBaseline, safety: .Default };
        }
        return CssParseError.UnexpectedToken;
    }
    if (asciiEqIgnoreCase(first, "baseline")) {
        return ParsedAlignItems{ keyword: .Baseline, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "stretch")) {
        return ParsedAlignItems{ keyword: .Stretch, safety: .Default };
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `align-items` string with `safe` / `unsafe` modifier metadata.
pub fn parseAlignItemsWithSafety(input: string): ParsedAlignItems ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseAlignItemsWithSafetyFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `align-items` string into `AlignItems` (accepting optional `safe` / `unsafe` prefix).
pub fn parseAlignItems(input: string): AlignItems ! CssParseError {
    const parsed = parseAlignItemsWithSafety(input)?;
    return parsed.keyword;
}

fn alignItemsToSelf(item: AlignItems): AlignSelf {
    switch (item) {
        .Start => return .Start,
        .End => return .End,
        .FlexStart => return .FlexStart,
        .FlexEnd => return .FlexEnd,
        .Center => return .Center,
        .Baseline => return .Baseline,
        .LastBaseline => return .LastBaseline,
        .Stretch => return .Stretch,
    }
}

/// Parse a CSS `align-self` value with `safe` / `unsafe` modifier support from a `CssParser`.
///
/// Overrides the parent node's `AlignItems` property (accepts `"auto"` in addition to all
/// `align-items` values).
/// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/align-self)
pub fn parseAlignSelfWithSafetyFromParser(parser: *CssParser): ParsedAlignSelf ! CssParseError {
    const saved = parser.save();
    if (ident := parser.expectIdent() catch null) {
        if (asciiEqIgnoreCase(ident, "auto")) {
            return ParsedAlignSelf{ keyword: .Auto, safety: .Default };
        }
    }
    parser.restore(saved);
    const parsed = parseAlignItemsWithSafetyFromParser(parser)?;
    return ParsedAlignSelf{
        keyword: alignItemsToSelf(parsed.keyword),
        safety: parsed.safety,
        is_normal: parsed.is_normal,
        is_self_start: parsed.is_self_start,
        is_self_end: parsed.is_self_end,
    };
}

/// Parse a CSS `align-self` string with `safe` / `unsafe` modifier metadata.
pub fn parseAlignSelfWithSafety(input: string): ParsedAlignSelf ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseAlignSelfWithSafetyFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `align-self` string into `AlignSelf` (accepting `"auto"` and `safe` / `unsafe` prefixes).
pub fn parseAlignSelf(input: string): AlignSelf ! CssParseError {
    const parsed = parseAlignSelfWithSafety(input)?;
    return parsed.keyword;
}

/// Parse a CSS `justify-items` string into `AlignItems` (accepting optional `safe` / `unsafe` prefix).
///
/// Used to control how child nodes are aligned in the inline axis in CSS Grid.
/// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/justify-items)
pub fn parseJustifyItems(input: string): AlignItems ! CssParseError {
    return parseAlignItems(input);
}

/// Parse a CSS `justify-self` string into `AlignSelf` (accepting `"auto"` and `safe` / `unsafe` prefixes).
///
/// Overrides the parent node's `JustifyItems` property in the inline axis in CSS Grid.
/// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/justify-self)
pub fn parseJustifySelf(input: string): AlignSelf ! CssParseError {
    return parseAlignSelf(input);
}

fn parseSafeAlignContentKeyword(pos: string, safety: ParseAlignmentSafety): ParsedAlignContent ! CssParseError {
    if (asciiEqIgnoreCase(pos, "start")) {
        return ParsedAlignContent{ keyword: .Start, safety: safety };
    }
    if (asciiEqIgnoreCase(pos, "end")) {
        return ParsedAlignContent{ keyword: .End, safety: safety };
    }
    if (asciiEqIgnoreCase(pos, "flex-start")) {
        return ParsedAlignContent{ keyword: .FlexStart, safety: safety };
    }
    if (asciiEqIgnoreCase(pos, "flex-end")) {
        return ParsedAlignContent{ keyword: .FlexEnd, safety: safety };
    }
    if (asciiEqIgnoreCase(pos, "center")) {
        return ParsedAlignContent{ keyword: .Center, safety: safety };
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `align-content` value with full `safe` / `unsafe` overflow-position modifier support
/// from a `CssParser`.
///
/// Sets the distribution of space between and around content items.
/// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/align-content)
pub fn parseAlignContentWithSafetyFromParser(parser: *CssParser): ParsedAlignContent ! CssParseError {
    const first = parser.expectIdent()?;
    if (asciiEqIgnoreCase(first, "safe")) {
        const pos = parser.expectIdent()?;
        return parseSafeAlignContentKeyword(pos, .Safe);
    }
    if (asciiEqIgnoreCase(first, "unsafe")) {
        const pos = parser.expectIdent()?;
        return parseSafeAlignContentKeyword(pos, .Unsafe);
    }
    if (asciiEqIgnoreCase(first, "normal")) {
        return ParsedAlignContent{ keyword: .Stretch, safety: .Default, is_normal: true };
    }
    if (asciiEqIgnoreCase(first, "start")) {
        return ParsedAlignContent{ keyword: .Start, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "end")) {
        return ParsedAlignContent{ keyword: .End, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "flex-start")) {
        return ParsedAlignContent{ keyword: .FlexStart, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "flex-end")) {
        return ParsedAlignContent{ keyword: .FlexEnd, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "center")) {
        return ParsedAlignContent{ keyword: .Center, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "stretch")) {
        return ParsedAlignContent{ keyword: .Stretch, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "space-between")) {
        return ParsedAlignContent{ keyword: .SpaceBetween, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "space-evenly")) {
        return ParsedAlignContent{ keyword: .SpaceEvenly, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "space-around")) {
        return ParsedAlignContent{ keyword: .SpaceAround, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "baseline")) {
        return ParsedAlignContent{ keyword: .Baseline, safety: .Default };
    }
    if (asciiEqIgnoreCase(first, "first")) {
        const second = parser.expectIdent()?;
        if (asciiEqIgnoreCase(second, "baseline")) {
            return ParsedAlignContent{ keyword: .Baseline, safety: .Default };
        }
        return CssParseError.UnexpectedToken;
    }
    if (asciiEqIgnoreCase(first, "last")) {
        const second = parser.expectIdent()?;
        if (asciiEqIgnoreCase(second, "baseline")) {
            return ParsedAlignContent{ keyword: .LastBaseline, safety: .Default };
        }
        return CssParseError.UnexpectedToken;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `align-content` string with `safe` / `unsafe` modifier metadata.
pub fn parseAlignContentWithSafety(input: string): ParsedAlignContent ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseAlignContentWithSafetyFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS `align-content` string into `AlignContent` (accepting optional `safe` / `unsafe` prefix).
pub fn parseAlignContent(input: string): AlignContent ! CssParseError {
    const parsed = parseAlignContentWithSafety(input)?;
    return parsed.keyword;
}

fn alignContentToJustify(ac: AlignContent): JustifyContent {
    switch (ac) {
        .Start => return .Start,
        .End => return .End,
        .FlexStart => return .FlexStart,
        .FlexEnd => return .FlexEnd,
        .Center => return .Center,
        .Stretch => return .Stretch,
        .SpaceBetween => return .SpaceBetween,
        .SpaceEvenly => return .SpaceEvenly,
        .SpaceAround => return .SpaceAround,
        .Baseline => return .Start,
        .LastBaseline => return .End,
    }
}

/// Parse a CSS `justify-content` string with `safe` / `unsafe` modifier metadata.
///
/// Sets the distribution of space between and around content items along the main/inline axis.
/// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/justify-content)
pub fn parseJustifyContentWithSafety(input: string): ParsedJustifyContent ! CssParseError {
    const parsed = parseAlignContentWithSafety(input)?;
    return ParsedJustifyContent{
        keyword: alignContentToJustify(parsed.keyword),
        safety: parsed.safety,
        is_normal: parsed.is_normal,
    };
}

/// Parse a CSS `justify-content` string into `JustifyContent` (accepting optional `safe` / `unsafe` prefix).
pub fn parseJustifyContent(input: string): JustifyContent ! CssParseError {
    const parsed = parseJustifyContentWithSafety(input)?;
    return parsed.keyword;
}

// ============================================================================
// 6. CSS Grid Parsers (from vendor/taffy/src/style/grid.rs)
// ============================================================================

/// Saturates an `i32` to the range representable by `i16`.
fn saturatingI16(value: i32): i16 {
    if (value < -32768) {
        return -32768;
    }
    if (value > 32767) {
        return 32767;
    }
    return value as i16;
}

/// Saturates an `i32` to the range representable by `u16`.
fn saturatingU16(value: i32): u16 {
    if (value < 0) {
        return 0;
    }
    if (value > 65535) {
        return 65535;
    }
    return value as u16;
}

/// Parse a CSS `grid-auto-flow` property value from a `CssParser`.
///
/// Supports `"row"`, `"column"`, `"dense"`, `"row dense"`, `"dense row"`, `"column dense"`,
/// and `"dense column"`.
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/grid-auto-flow>.
pub fn parseGridAutoFlowFromParser(parser: *CssParser): GridAutoFlow ! CssParseError {
    let has_row = false;
    let has_column = false;
    let dense = false;

    let step: usize = 0;
    while (step < 2) : (step += 1) {
        const saved = parser.save();
        if (ident := parser.expectIdent() catch null) {
            if (asciiEqIgnoreCase(ident, "row")) {
                has_row = true;
                has_column = false;
            } else if (asciiEqIgnoreCase(ident, "column")) {
                has_column = true;
                has_row = false;
            } else if (asciiEqIgnoreCase(ident, "dense")) {
                dense = true;
            } else {
                return CssParseError.UnexpectedToken;
            }
        } else {
            parser.restore(saved);
            break;
        }
    }

    if (has_column) {
        if (dense) {
            return .ColumnDense;
        }
        return .Column;
    }
    if (dense) {
        return .RowDense;
    }
    if (has_row) {
        return .Row;
    }
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS `grid-auto-flow` string completely, ensuring the entire input is consumed.
pub fn parseGridAutoFlow(input: string): GridAutoFlow ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseGridAutoFlowFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS Grid line placement specification (`grid-row-start` / `grid-column-end`, etc.)
/// from a `CssParser`.
///
/// Supports:
/// - `"auto"`
/// - `<integer>` (non-zero; positive or negative line index)
/// - `"span <integer>"` / `"span"`
/// - `"<ident>"`
/// - `"<integer> <ident>"` / `"<ident> <integer>"`
/// - `"span <integer> <ident>"` / `"span <ident> <integer>"` / `"span <ident>"`
///
/// [Specification](https://www.w3.org/TR/css3-grid-layout/#typedef-grid-row-start-grid-line)
pub fn parseGridPlacementFromParser(parser: *CssParser): GridPlacement ! CssParseError {
    let is_span = false;
    let number: i32? = null;
    let ident: string? = null;

    while (!parser.isExhausted()) {
        const saved = parser.save();
        if (tok_ident := parser.expectIdent() catch null) {
            if (asciiEqIgnoreCase(tok_ident, "auto")) {
                if (is_span || number != null || ident != null) {
                    return CssParseError.UnexpectedToken;
                }
                parser.expectExhausted()?;
                return GridPlacement.auto();
            }
            if (asciiEqIgnoreCase(tok_ident, "span")) {
                if (is_span) {
                    return CssParseError.UnexpectedToken;
                }
                is_span = true;
            } else {
                if (ident != null) {
                    return CssParseError.UnexpectedToken;
                }
                ident = tok_ident;
            }
            continue;
        }
        parser.restore(saved);

        if (tok_int := parser.expectInteger() catch null) {
            if (tok_int == 0 || number != null) {
                return CssParseError.UnexpectedToken;
            }
            number = tok_int;
            continue;
        }
        parser.restore(saved);

        return CssParseError.UnexpectedToken;
    }

    if (is_span) {
        if (line_name := ident) {
            if (n := number) {
                if (n < 0) {
                    return CssParseError.InvalidValue;
                }
                return GridPlacement.namedSpan(line_name, saturatingU16(n));
            }
            return GridPlacement.namedSpan(line_name, 1);
        }
        if (n := number) {
            if (n < 0) {
                return CssParseError.InvalidValue;
            }
            return GridPlacement.span(saturatingU16(n));
        }
        return GridPlacement.span(1);
    }

    if (line_name := ident) {
        if (n := number) {
            return GridPlacement.namedLine(line_name, saturatingI16(n));
        }
        return GridPlacement.namedLine(line_name, 1);
    }

    if (n := number) {
        return GridPlacement.line(saturatingI16(n));
    }

    return CssParseError.EndOfInput;
}

/// Parse a CSS `GridPlacement` string completely, ensuring the entire input is consumed.
pub fn parseGridPlacement(input: string): GridPlacement ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseGridPlacementFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS Grid minimum track sizing function (`MinTrackSizingFunction`) from a `CssParser`.
///
/// Supports `<percentage>`, `<length>` (`px`), unitless `0`, `"auto"`, `"min-content"`,
/// and `"max-content"`. Disallows `fr` and `fit-content(...)`.
pub fn parseMinTrackSizingFunctionFromParser(parser: *CssParser): TrackSizingFunction ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    if (lp := parseLengthPercentageFromParser(parser) catch null) {
        if (lp.kind == .Percent) {
            return TrackSizingFunction.percent(lp.value);
        }
        return TrackSizingFunction.length(lp.value);
    }
    parser.restore(saved);

    if (ident := parser.expectIdent() catch null) {
        if (asciiEqIgnoreCase(ident, "auto")) {
            return TrackSizingFunction.auto();
        }
        if (asciiEqIgnoreCase(ident, "min-content")) {
            return TrackSizingFunction.minContent();
        }
        if (asciiEqIgnoreCase(ident, "max-content")) {
            return TrackSizingFunction.maxContent();
        }
    }
    parser.restore(saved);
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS Grid minimum track sizing function string completely.
pub fn parseMinTrackSizingFunction(input: string): TrackSizingFunction ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseMinTrackSizingFunctionFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS Grid maximum track sizing function (`MaxTrackSizingFunction`) into a `CompactLength`
/// from a `CssParser`, preserving `fit-content(<px|%>|0)` tags.
///
/// Supports `<percentage>`, `<length>` (`px`), unitless `0`, non-negative `<flex>` (`fr`),
/// `"auto"`, `"min-content"`, `"max-content"`, and `"fit-content(<px> | <%> | 0)"`.
pub fn parseMaxTrackSizingCompactFromParser(parser: *CssParser): CompactLength ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    if (pct := parser.expectPercentage() catch null) {
        return CompactLength.percent(pct);
    }
    parser.restore(saved);

    if (dim := parser.expectDimension() catch null) {
        if (asciiEqIgnoreCase(dim.unit, "px")) {
            return CompactLength.length(dim.value);
        }
        if (asciiEqIgnoreCase(dim.unit, "fr") && dim.value >= 0.0) {
            return CompactLength.fr(dim.value);
        }
        parser.restore(saved);
        return CssParseError.UnexpectedToken;
    }
    parser.restore(saved);

    if (num := parser.expectNumber() catch null) {
        if (num == 0.0) {
            return CompactLength.zero();
        }
        parser.restore(saved);
        return CssParseError.UnexpectedToken;
    }
    parser.restore(saved);

    if (inner := parser.expectFunction("fit-content") catch null) {
        let inner_parser = CssParser.init(inner);
        const limit = parseLengthPercentageFromParser(&inner_parser)?;
        inner_parser.expectExhausted()?;
        return CompactLength.fitContent(limit);
    }
    parser.restore(saved);

    if (ident := parser.expectIdent() catch null) {
        if (asciiEqIgnoreCase(ident, "auto")) {
            return CompactLength.auto();
        }
        if (asciiEqIgnoreCase(ident, "min-content")) {
            return CompactLength.minContent();
        }
        if (asciiEqIgnoreCase(ident, "max-content")) {
            return CompactLength.maxContent();
        }
    }
    parser.restore(saved);
    return CssParseError.UnexpectedToken;
}

/// Convert a parsed `CompactLength` maximum track sizing function into a `TrackSizingFunction`.
fn compactMaxToTrackSizing(compact: CompactLength): TrackSizingFunction {
    if (compact.isLength()) {
        return TrackSizingFunction.length(compact.value());
    }
    if (compact.isPercent()) {
        return TrackSizingFunction.percent(compact.value());
    }
    if (compact.isFr()) {
        return TrackSizingFunction.fr(compact.value());
    }
    if (compact.isMinContent()) {
        return TrackSizingFunction.minContent();
    }
    if (compact.isMaxContent()) {
        return TrackSizingFunction.maxContent();
    }
    if (compact.isFitContentPx()) {
        // CSS Grid §7.2: fit-content(limit) behaves as minmax(auto, max-content) clamped at limit.
        return TrackSizingFunction.fitContentPx(compact.value());
    }
    if (compact.isFitContentPercent()) {
        return TrackSizingFunction.fitContentPercent(compact.value());
    }
    return TrackSizingFunction.auto();
}

/// Parse a CSS Grid maximum track sizing function (`MaxTrackSizingFunction`) from a `CssParser`.
pub fn parseMaxTrackSizingFunctionFromParser(parser: *CssParser): TrackSizingFunction ! CssParseError {
    const compact = parseMaxTrackSizingCompactFromParser(parser)?;
    return compactMaxToTrackSizing(compact);
}

/// Parse a CSS Grid maximum track sizing function string completely.
pub fn parseMaxTrackSizingFunction(input: string): TrackSizingFunction ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseMaxTrackSizingFunctionFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Parse a CSS Grid `TrackSizingFunction` from a `CssParser`.
///
/// Supports:
/// - `minmax(<min-track-sizing-function>, <max-track-sizing-function>)`
/// - `auto`, `min-content`, `max-content`
/// - `<length>` (`px`), `<percentage>` (`%`), unitless `0`, `<flex>` (`fr`)
/// - `fit-content(<length> | <percentage> | 0)`
///
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/grid-template-columns>.
pub fn parseTrackSizingFunctionFromParser(parser: *CssParser): TrackSizingFunction ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    // Try to parse a `minmax(min, max)` function
    if (inner := parser.expectFunction("minmax") catch null) {
        let inner_parser = CssParser.init(inner);
        const min_fn = parseMinTrackSizingFunctionFromParser(&inner_parser)?;
        inner_parser.expectComma()?;
        const max_fn = parseMaxTrackSizingFunctionFromParser(&inner_parser)?;
        inner_parser.expectExhausted()?;
        return TrackSizingFunction.minmax(min_fn, max_fn);
    }
    parser.restore(saved);

    // Else parse a single max track sizing function
    return parseMaxTrackSizingFunctionFromParser(parser);
}

/// Parse a CSS Grid `TrackSizingFunction` string completely, ensuring the entire input is consumed.
pub fn parseTrackSizingFunction(input: string): TrackSizingFunction ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseTrackSizingFunctionFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Discriminant for `RepetitionCount` in CSS Grid `repeat(...)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RepetitionCountKind {
    /// Auto-repeating tracks generated to fill the container (`auto-fill`).
    /// See <https://developer.mozilla.org/en-US/docs/Web/CSS/repeat#auto-fill>.
    AutoFill,
    /// Auto-repeating tracks generated to fit the container (`auto-fit`).
    /// See <https://developer.mozilla.org/en-US/docs/Web/CSS/repeat#auto-fit>.
    AutoFit,
    /// The specified tracks are repeated an exact positive number of times (`N`).
    Count,
}

/// The first argument to a repeated track definition (`repeat(N | auto-fill | auto-fit, ...)`).
///
/// See <https://www.w3.org/TR/css-grid-1/#auto-repeat>.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RepetitionCount {
    kind: RepetitionCountKind = .Count;
    // The specified tracks should be repeated exacts N times
    count: u16 = 1;

    /// Construct an exact repetition count `N`.
    static fn exact(n: u16): RepetitionCount {
        return RepetitionCount{ kind: .Count, count: n };
    }

    /// Construct an `auto-fill` repetition count.
    static fn autoFill(): RepetitionCount {
        return RepetitionCount{ kind: .AutoFill, count: 1 };
    }

    /// Construct an `auto-fit` repetition count.
    static fn autoFit(): RepetitionCount {
        return RepetitionCount{ kind: .AutoFit, count: 1 };
    }
}

/// Parse a CSS Grid `RepetitionCount` (`<positive-integer>` | `"auto-fill"` | `"auto-fit"`)
/// from a `CssParser`.
pub fn parseRepetitionCountFromParser(parser: *CssParser): RepetitionCount ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    if (n := parser.expectInteger() catch null) {
        if (n > 0) {
            return RepetitionCount.exact(saturatingU16(n));
        }
        parser.restore(saved);
        return CssParseError.UnexpectedToken;
    }
    parser.restore(saved);

    if (ident := parser.expectIdent() catch null) {
        if (asciiEqIgnoreCase(ident, "auto-fit")) {
            return RepetitionCount.autoFit();
        }
        if (asciiEqIgnoreCase(ident, "auto-fill")) {
            return RepetitionCount.autoFill();
        }
    }
    parser.restore(saved);
    return CssParseError.UnexpectedToken;
}

/// Parse a CSS Grid `RepetitionCount` string completely, ensuring the entire input is consumed.
pub fn parseRepetitionCount(input: string): RepetitionCount ! CssParseError {
    let parser = CssParser.init(input);
    const val = parseRepetitionCountFromParser(&parser)?;
    parser.expectExhausted()?;
    return val;
}

/// Maximum number of top-level track components supported by stack-allocated `GridTemplateTrackList`.
pub const MAX_PARSED_GRID_TRACKS: usize = 128;
/// Maximum number of inner tracks supported inside a single `repeat(...)` expression.
pub const MAX_PARSED_REPEAT_TRACKS: usize = 16;
/// Maximum number of named grid line entries supported by `GridTemplateTrackList`.
pub const MAX_PARSED_GRID_LINE_NAMES: usize = 128;

/// Zero-allocation parsed result of `grid-template-columns` / `grid-template-rows`,
/// containing top-level tracks (including `repeat(N | auto-fill | auto-fit, ...)`),
/// optional multi-track repeat storage, and positional `[line-name ...]` declarations.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridTemplateTrackList {
    tracks: [128]TrackSizingFunction = [TrackSizingFunction.auto(); 128];
    track_len: usize = 0;
    line_names: [128]NamedGridLine = [NamedGridLine{}; 128];
    line_name_len: usize = 0;

    /// Returns true if no tracks were parsed.
    fn isEmpty(): bool {
        return _.track_len == 0;
    }

    /// Number of parsed top-level track components.
    fn len(): usize {
        return _.track_len;
    }

    /// Number of parsed named grid lines.
    fn lineNameCount(): usize {
        return _.line_name_len;
    }

    /// Get the `idx`-th parsed track component, or `null` if out of bounds.
    fn getTrack(idx: usize): TrackSizingFunction? {
        if (idx >= _.track_len) {
            return null;
        }
        return _.tracks[idx];
    }

    /// Get the `idx`-th parsed `NamedGridLine`, or `null` if out of bounds.
    fn getLineName(idx: usize): NamedGridLine? {
        if (idx >= _.line_name_len) {
            return null;
        }
        return _.line_names[idx];
    }

    /// Append a single parsed track component.
    fn pushTrack(*_, track: TrackSizingFunction): void ! CssParseError {
        if (_.track_len >= MAX_PARSED_GRID_TRACKS) {
            return CssParseError.CapacityExceeded;
        }
        _.tracks[_.track_len] = track;
        _.track_len += 1;
    }

    /// Append a named grid line entry.
    fn pushLineName(*_, line_name: string, line_idx: u16): void ! CssParseError {
        if (_.line_name_len >= MAX_PARSED_GRID_LINE_NAMES) {
            return CssParseError.CapacityExceeded;
        }
        _.line_names[_.line_name_len] = NamedGridLine{ name: line_name, line: line_idx };
        _.line_name_len += 1;
    }
}

/// Zero-allocation parsed result of `grid-auto-columns` / `grid-auto-rows`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridAutoTrackList {
    tracks: [128]TrackSizingFunction = [TrackSizingFunction.auto(); 128];
    track_len: usize = 0;

    /// Returns true if no tracks were parsed.
    fn isEmpty(): bool {
        return _.track_len == 0;
    }

    /// Number of parsed auto-track sizing functions.
    fn len(): usize {
        return _.track_len;
    }

    /// Get the `idx`-th parsed auto-track sizing function, or `null` if out of bounds.
    fn getTrack(idx: usize): TrackSizingFunction? {
        if (idx >= _.track_len) {
            return null;
        }
        return _.tracks[idx];
    }

    /// Append a parsed track sizing function.
    fn pushTrack(*_, track: TrackSizingFunction): void ! CssParseError {
        if (_.track_len >= MAX_PARSED_GRID_TRACKS) {
            return CssParseError.CapacityExceeded;
        }
        _.tracks[_.track_len] = track;
        _.track_len += 1;
    }
}

/// Try to parse a `[line-name-1 line-name-2 ...]` block at the current cursor and append each
/// identifier to `out` at 1-based line index `line_idx`.
fn tryParseLineNamesInto(parser: *CssParser, out: *GridTemplateTrackList, line_idx: u16): void ! CssParseError {
    const saved = parser.save();
    if (inner := parser.expectSquareBracketBlock() catch null) {
        let inner_parser = CssParser.init(inner);
        while (!inner_parser.isExhausted()) {
            const name = inner_parser.expectIdent()?;
            out.pushLineName(name, line_idx)?;
        }
        return;
    }
    parser.restore(saved);
}

/// Parse a single CSS Grid template component (`repeat(N | auto-fill | auto-fit, ...)` or
/// a standalone `TrackSizingFunction`) from a `CssParser`, appending resolved track components
/// into `out`.
///
/// For single-track `repeat(count, track)`, emits an inline `TrackSizingFunction.repeatCount` /
/// `repeatAutoFill` / `repeatAutoFit`. For multi-track `repeat(N, t1 t2 ...)`, expands the
/// repeated pattern `N` times into `out` (and for multi-track `auto-fill` / `auto-fit`, emits
/// each repeated track component in order).
///
/// See <https://developer.mozilla.org/en-US/docs/Web/CSS/grid-template-columns>.
pub fn parseGridTemplateComponentInto(parser: *CssParser, out: *GridTemplateTrackList): void ! CssParseError {
    parser.skipWhitespace();
    const saved = parser.save();

    if (inner := parser.expectFunction("repeat") catch null) {
        let inner_parser = CssParser.init(inner);
        const rep_count = parseRepetitionCountFromParser(&inner_parser)?;
        inner_parser.expectComma()?;

        let inner_tracks: [16]TrackSizingFunction = [TrackSizingFunction.auto(); 16];
        let inner_len: usize = 0;

        // Parse optional leading `[line-names]` and track sequence inside `repeat(...)`.
        const saved_br = inner_parser.save();
        if (br := inner_parser.expectSquareBracketBlock() catch null) {
            let br_p = CssParser.init(br);
            while (!br_p.isExhausted()) {
                * = br_p.expectIdent()?;
            }
        } else {
            inner_parser.restore(saved_br);
        }

        while (!inner_parser.isExhausted()) {
            if (inner_len >= MAX_PARSED_REPEAT_TRACKS) {
                return CssParseError.CapacityExceeded;
            }
            inner_tracks[inner_len] = parseTrackSizingFunctionFromParser(&inner_parser)?;
            inner_len += 1;

            const saved_after = inner_parser.save();
            if (br := inner_parser.expectSquareBracketBlock() catch null) {
                let br_p = CssParser.init(br);
                while (!br_p.isExhausted()) {
                    * = br_p.expectIdent()?;
                }
            } else {
                inner_parser.restore(saved_after);
            }
        }

        if (inner_len == 0) {
            return CssParseError.EndOfInput;
        }

        if (inner_len == 1) {
            const single = inner_tracks[0];
            switch (rep_count.kind) {
                .Count => {
                    out.pushTrack(TrackSizingFunction.repeatCount(rep_count.count, single))?;
                }
                .AutoFill => {
                    out.pushTrack(TrackSizingFunction.repeatAutoFill(single))?;
                }
                .AutoFit => {
                    out.pushTrack(TrackSizingFunction.repeatAutoFit(single))?;
                }
            }
            return;
        }

        // Multi-track repeat: expand exact counts into `out`; for auto-fill/auto-fit push pattern.
        if (rep_count.kind == .Count) {
            let r: u16 = 0;
            while (r < rep_count.count) : (r += 1) {
                let j: usize = 0;
                while (j < inner_len) : (j += 1) {
                    out.pushTrack(inner_tracks[j])?;
                }
            }
            return;
        }

        let j: usize = 0;
        while (j < inner_len) : (j += 1) {
            if (rep_count.kind == .AutoFill) {
                out.pushTrack(TrackSizingFunction.repeatAutoFill(inner_tracks[j]))?;
            } else {
                out.pushTrack(TrackSizingFunction.repeatAutoFit(inner_tracks[j]))?;
            }
        }
        return;
    }
    parser.restore(saved);

    const track = parseTrackSizingFunctionFromParser(parser)?;
    out.pushTrack(track)?;
}

/// Parse a single CSS Grid template component (`repeat(...)` or `TrackSizingFunction`) from a string.
pub fn parseGridTemplateComponent(input: string): TrackSizingFunction ! CssParseError {
    let parser = CssParser.init(input);
    let list = GridTemplateTrackList{};
    parseGridTemplateComponentInto(&parser, &list)?;
    parser.expectExhausted()?;
    if (first := list.getTrack(0)) {
        return first;
    }
    return CssParseError.EndOfInput;
}

/// Parse a full CSS `grid-template-columns` or `grid-template-rows` track list from a `CssParser`.
///
/// Supports arbitrary sequences of track sizing functions, `minmax(...)`, `fit-content(...)`,
/// `repeat(N | auto-fill | auto-fit, ...)`, and optional `[line-name ...]` line name blocks.
///
/// Line name groups are positional (1-based line index), matching CSS Grid Level 1.
pub fn parseGridTemplateTracksFromParser(parser: *CssParser): GridTemplateTrackList ! CssParseError {
    let out = GridTemplateTrackList{};
    let line_idx: u16 = 1;

    tryParseLineNamesInto(parser, &out, line_idx)?;

    while (!parser.isExhausted()) {
        const before_len = out.track_len;
        parseGridTemplateComponentInto(parser, &out)?;
        const added = out.track_len - before_len;
        if (added > 0) {
            line_idx += added as u16;
        }
        tryParseLineNamesInto(parser, &out, line_idx)?;
    }

    if (out.isEmpty()) {
        return CssParseError.EndOfInput;
    }
    return out;
}

/// Parse a full CSS `grid-template-columns` / `grid-template-rows` string completely.
pub fn parseGridTemplateTracks(input: string): GridTemplateTrackList ! CssParseError {
    let parser = CssParser.init(input);
    const tracks = parseGridTemplateTracksFromParser(&parser)?;
    parser.expectExhausted()?;
    return tracks;
}

/// Parse a CSS `grid-auto-columns` or `grid-auto-rows` track list from a `CssParser`.
pub fn parseGridAutoTracksFromParser(parser: *CssParser): GridAutoTrackList ! CssParseError {
    let out = GridAutoTrackList{};
    while (!parser.isExhausted()) {
        const track = parseTrackSizingFunctionFromParser(parser)?;
        out.pushTrack(track)?;
    }
    if (out.isEmpty()) {
        return CssParseError.EndOfInput;
    }
    return out;
}

/// Parse a CSS `grid-auto-columns` / `grid-auto-rows` string completely.
pub fn parseGridAutoTracks(input: string): GridAutoTrackList ! CssParseError {
    let parser = CssParser.init(input);
    const tracks = parseGridAutoTracksFromParser(&parser)?;
    parser.expectExhausted()?;
    return tracks;
}
