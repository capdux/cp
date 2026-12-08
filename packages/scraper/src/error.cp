// scraper/src/error.cp
// Selector parsing error kinds and diagnostics matching crates.io/scraper@0.29.0 (src/error.rs).

const std = @import("std");

/// Category of CSS selector parse error (`scraper::error::SelectorErrorKind`).
pub enum SelectorErrorKind: u8 {
    Ok = 0,
    EmptySelector = 1,
    DanglingCombinator = 2,
    EmptyNegation = 3,
    UnexpectedToken = 4,
    UnexpectedEof = 5,
    ExpectedIdent = 6,
    ExpectedAttributeName = 7,
    ExpectedAttributeOperator = 8,
    ExpectedAttributeValue = 9,
    ExpectedClosingBracket = 10,
    ExpectedClosingParen = 11,
    UnsupportedPseudoClass = 12,
    InvalidNthExpression = 13,
    ExpectedNamespace = 14,
}

/// Zig error set for selector parsing failures.
pub const ScraperError = error {
    EmptySelector,
    DanglingCombinator,
    EmptyNegation,
    UnexpectedToken,
    UnexpectedEof,
    ExpectedIdent,
    ExpectedAttributeName,
    ExpectedAttributeOperator,
    ExpectedAttributeValue,
    ExpectedClosingBracket,
    ExpectedClosingParen,
    UnsupportedPseudoClass,
    InvalidNthExpression,
    ExpectedNamespace,
    OutOfMemory,
};

/// Structured selector parse error with byte offset and human-readable message.
pub struct SelectorError {
    pub kind: SelectorErrorKind,
    pub offset: usize,
    pub token: []const u8,

    pub static fn ok(): SelectorError {
        return SelectorError { kind: SelectorErrorKind.Ok, offset: 0, token: "" };
    }

    pub static fn init(kind: SelectorErrorKind, offset: usize, token: []const u8): SelectorError {
        return SelectorError { kind: kind, offset: offset, token: token };
    }

    pub fn isOk(): bool {
        return _.kind == SelectorErrorKind.Ok;
    }

    pub fn toError(): ScraperError {
        return switch (_.kind) {
            SelectorErrorKind.Ok => ScraperError.UnexpectedToken,
            SelectorErrorKind.EmptySelector => ScraperError.EmptySelector,
            SelectorErrorKind.DanglingCombinator => ScraperError.DanglingCombinator,
            SelectorErrorKind.EmptyNegation => ScraperError.EmptyNegation,
            SelectorErrorKind.UnexpectedToken => ScraperError.UnexpectedToken,
            SelectorErrorKind.UnexpectedEof => ScraperError.UnexpectedEof,
            SelectorErrorKind.ExpectedIdent => ScraperError.ExpectedIdent,
            SelectorErrorKind.ExpectedAttributeName => ScraperError.ExpectedAttributeName,
            SelectorErrorKind.ExpectedAttributeOperator => ScraperError.ExpectedAttributeOperator,
            SelectorErrorKind.ExpectedAttributeValue => ScraperError.ExpectedAttributeValue,
            SelectorErrorKind.ExpectedClosingBracket => ScraperError.ExpectedClosingBracket,
            SelectorErrorKind.ExpectedClosingParen => ScraperError.ExpectedClosingParen,
            SelectorErrorKind.UnsupportedPseudoClass => ScraperError.UnsupportedPseudoClass,
            SelectorErrorKind.InvalidNthExpression => ScraperError.InvalidNthExpression,
            SelectorErrorKind.ExpectedNamespace => ScraperError.ExpectedNamespace,
        };
    }

    pub fn message(): []const u8 {
        return switch (_.kind) {
            SelectorErrorKind.Ok => "ok",
            SelectorErrorKind.EmptySelector => "empty CSS selector",
            SelectorErrorKind.DanglingCombinator => "dangling combinator in selector",
            SelectorErrorKind.EmptyNegation => "empty :not() selector list",
            SelectorErrorKind.UnexpectedToken => "unexpected token in selector",
            SelectorErrorKind.UnexpectedEof => "unexpected end of selector input",
            SelectorErrorKind.ExpectedIdent => "expected identifier in selector",
            SelectorErrorKind.ExpectedAttributeName => "expected attribute name after '['",
            SelectorErrorKind.ExpectedAttributeOperator => "expected attribute match operator",
            SelectorErrorKind.ExpectedAttributeValue => "expected attribute value",
            SelectorErrorKind.ExpectedClosingBracket => "expected closing ']' in attribute selector",
            SelectorErrorKind.ExpectedClosingParen => "expected closing ')' in pseudo-class",
            SelectorErrorKind.UnsupportedPseudoClass => "unsupported pseudo-class or pseudo-element",
            SelectorErrorKind.InvalidNthExpression => "invalid An+B expression in :nth-* pseudo-class",
            SelectorErrorKind.ExpectedNamespace => "expected namespace or identifier after '|'",
        };
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        if (_.token.len > 0) {
            return std.fmt.allocPrint(allocator, "{s} at byte {d} near '{s}'", .{ _.message(), _.offset, _.token });
        }
        return std.fmt.allocPrint(allocator, "{s} at byte {d}", .{ _.message(), _.offset });
    }
}

export {
    SelectorErrorKind,
    ScraperError,
    SelectorError,
};
