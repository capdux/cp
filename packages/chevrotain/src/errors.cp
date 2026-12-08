// Chevrotain Recognition Exceptions and Default Parser Error Message Provider.
import { strEq } from "cap:ascii";
import {
    TokenType,
    IToken,
    EOF,
    EOF_TOKEN_IDX,
    tokenLabel,
    tokenName,
} from "./tokens.cp";
import { TokenPath } from "./grammar_analysis.cp";
const std = @import("std");

/// Canonical recognition exception name constants matching upstream `exceptions_public.ts`.
pub const MISMATCHED_TOKEN_EXCEPTION: string = "MismatchedTokenException";
pub const NO_VIABLE_ALT_EXCEPTION: string = "NoViableAltException";
pub const EARLY_EXIT_EXCEPTION: string = "EarlyExitException";
pub const NOT_ALL_INPUT_PARSED_EXCEPTION: string = "NotAllInputParsedException";

/// Discriminator enum for the 4 Chevrotain recognition exception types.
pub enum RecognitionExceptionKind {
    MismatchedToken,
    NoViableAlt,
    EarlyExit,
    NotAllInputParsed,

    fn exceptionName(): string {
        return switch (_) {
            .MismatchedToken => MISMATCHED_TOKEN_EXCEPTION,
            .NoViableAlt => NO_VIABLE_ALT_EXCEPTION,
            .EarlyExit => EARLY_EXIT_EXCEPTION,
            .NotAllInputParsed => NOT_ALL_INPUT_PARSED_EXCEPTION,
        };
    }
}

/// Checks whether an error name corresponds to one of the 4 Chevrotain recognition exceptions.
pub fn isRecognitionException(error_name: string): bool {
    return strEq(error_name, MISMATCHED_TOKEN_EXCEPTION) ||
        strEq(error_name, NO_VIABLE_ALT_EXCEPTION) ||
        strEq(error_name, EARLY_EXIT_EXCEPTION) ||
        strEq(error_name, NOT_ALL_INPUT_PARSED_EXCEPTION);
}

/// Parser call-stack context captured at the moment a recognition exception occurred.
pub struct IRecognizerContext {
    ruleStack: std.ArrayListUnmanaged(string) = .empty,
    ruleOccurrenceStack: std.ArrayListUnmanaged(usize) = .empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.ruleStack.deinit(allocator);
        _.ruleOccurrenceStack.deinit(allocator);
    }

    fn clone(allocator: std.mem.Allocator): IRecognizerContext! {
        let copy = IRecognizerContext{
            ruleStack: .empty,
            ruleOccurrenceStack: .empty,
        };
        errdefer copy.deinit(allocator);
        for (r of _.ruleStack.items) {
            try copy.ruleStack.append(allocator, r);
        }
        for (occ of _.ruleOccurrenceStack.items) {
            try copy.ruleOccurrenceStack.append(allocator, occ);
        }
        return copy;
    }

    fn topRuleName(): string {
        if (_.ruleStack.items.len == 0) return "";
        return _.ruleStack.items[_.ruleStack.items.len - 1];
    }
}

/// Unified Chevrotain recognition exception record stored in `parser.errors`.
pub struct IRecognitionException {
    kind: RecognitionExceptionKind = .MismatchedToken,
    name: string = MISMATCHED_TOKEN_EXCEPTION,
    message: string = "",
    token: IToken = IToken{},
    previousToken: IToken = IToken{},
    context: IRecognizerContext = IRecognizerContext{},
    resyncedTokens: std.ArrayListUnmanaged(IToken) = .empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.context.deinit(allocator);
        _.resyncedTokens.deinit(allocator);
    }

    fn isMismatchedToken(): bool {
        return _.kind == .MismatchedToken;
    }

    fn isNoViableAlt(): bool {
        return _.kind == .NoViableAlt;
    }

    fn isEarlyExit(): bool {
        return _.kind == .EarlyExit;
    }

    fn isNotAllInputParsed(): bool {
        return _.kind == .NotAllInputParsed;
    }
}

/// Typed helper constructors matching upstream `MismatchedTokenException`,
/// `NoViableAltException`, `EarlyExitException`, and `NotAllInputParsedException`.
pub struct MismatchedTokenException {
    static fn init(message: string, token: IToken, previous_token: IToken): IRecognitionException {
        return IRecognitionException{
            kind: .MismatchedToken,
            name: MISMATCHED_TOKEN_EXCEPTION,
            message: message,
            token: token,
            previousToken: previous_token,
            context: IRecognizerContext{},
            resyncedTokens: .empty,
        };
    }
}

pub struct NoViableAltException {
    static fn init(message: string, token: IToken, previous_token: IToken): IRecognitionException {
        return IRecognitionException{
            kind: .NoViableAlt,
            name: NO_VIABLE_ALT_EXCEPTION,
            message: message,
            token: token,
            previousToken: previous_token,
            context: IRecognizerContext{},
            resyncedTokens: .empty,
        };
    }
}

pub struct EarlyExitException {
    static fn init(message: string, token: IToken, previous_token: IToken): IRecognitionException {
        return IRecognitionException{
            kind: .EarlyExit,
            name: EARLY_EXIT_EXCEPTION,
            message: message,
            token: token,
            previousToken: previous_token,
            context: IRecognizerContext{},
            resyncedTokens: .empty,
        };
    }
}

pub struct NotAllInputParsedException {
    static fn init(message: string, token: IToken): IRecognitionException {
        return IRecognitionException{
            kind: .NotAllInputParsed,
            name: NOT_ALL_INPUT_PARSED_EXCEPTION,
            message: message,
            token: token,
            previousToken: IToken{},
            context: IRecognizerContext{},
            resyncedTokens: .empty,
        };
    }
}

// ============================================================================
// Default Parser Error Message Provider (mirrors `parse/errors_public.ts`)
// ============================================================================

/// Options for building a `MismatchedTokenException` message.
pub struct MismatchTokenMessageOpts {
    expected: TokenType = EOF,
    actual: IToken = IToken{},
    previous: IToken = IToken{},
    ruleName: string = "",
}

/// Options for building a `NoViableAltException` message.
pub struct NoViableAltMessageOpts {
    expectedPathsPerAlt: []const []const TokenPath = [],
    actual: []const IToken = [],
    previous: IToken = IToken{},
    customUserDescription: string = "",
    ruleName: string = "",
}

/// Options for building an `EarlyExitException` message.
pub struct EarlyExitMessageOpts {
    expectedIterationPaths: []const TokenPath = [],
    actual: []const IToken = [],
    previous: IToken = IToken{},
    customUserDescription: string = "",
    ruleName: string = "",
}

/// Options for building a `NotAllInputParsedException` message.
pub struct NotAllInputParsedMessageOpts {
    firstRedundant: IToken = IToken{},
    ruleName: string = "",
}

/// Truncates a token image for concise error messages.
pub fn truncateTokenImage(image: string, max_len: usize): string {
    if (image.len <= max_len) return image;
    return image[0..max_len];
}

/// Formats a single `TokenPath` as `[TokA, TokB]` into `buf`.
pub fn formatTokenPath(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    path: *const TokenPath,
)! {
    try buf.append(allocator, '[');
    let i: usize = 0;
    while (i < path.tokens.items.len) : (i += 1) {
        if (i > 0) try buf.appendSlice(allocator, ", ");
        try buf.appendSlice(allocator, tokenLabel(path.tokens.items[i]));
    }
    try buf.append(allocator, ']');
}

/// Formats a list of `TokenPath` sequences into a human-readable expectation list.
pub fn formatExpectedPaths(
    allocator: std.mem.Allocator,
    paths: []const TokenPath,
): string! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        if (i > 0) try buf.appendSlice(allocator, "\n  or ");
        try formatTokenPath(allocator, *buf, &paths[i]);
    }
    return try buf.toOwnedSlice(allocator);
}

/// Formats a token's 1-based line/column position suffix when available.
pub fn formatTokenLocation(allocator: std.mem.Allocator, tok: IToken): string! {
    if (tok.startLine > 0 && tok.startColumn > 0) {
        return try std.fmt.allocPrint(
            allocator,
            " (line: {d}, column: {d})",
            .{ tok.startLine, tok.startColumn },
        );
    }
    return try allocator.dupe(u8, "");
}

/// Default parser error message provider matching upstream `defaultParserErrorProvider`.
pub struct DefaultParserErrorProvider {
    static fn buildMismatchTokenMessage(
        allocator: std.mem.Allocator,
        opts: MismatchTokenMessageOpts,
    ): string! {
        const expected_label = tokenLabel(opts.expected);
        const actual_desc = if (opts.actual.isEOF())
            "EOF"
        else
            truncateTokenImage(opts.actual.image, 40);
        const loc = try formatTokenLocation(allocator, opts.actual);
        defer allocator.free(loc);

        if (opts.ruleName.len > 0) {
            return try std.fmt.allocPrint(
                allocator,
                "Expecting token of type --> {s} <-- but found --> '{s}' <--{s} in rule '{s}'",
                .{ expected_label, actual_desc, loc, opts.ruleName },
            );
        }
        return try std.fmt.allocPrint(
            allocator,
            "Expecting token of type --> {s} <-- but found --> '{s}' <--{s}",
            .{ expected_label, actual_desc, loc },
        );
    }

    static fn buildNoViableAltMessage(
        allocator: std.mem.Allocator,
        opts: NoViableAltMessageOpts,
    ): string! {
        const actual_tok = if (opts.actual.len > 0) opts.actual[0] else IToken{ tokenTypeIdx: EOF_TOKEN_IDX, tokenTypeName: "EOF" };
        const actual_desc = if (actual_tok.isEOF()) "EOF" else truncateTokenImage(actual_tok.image, 40);
        const loc = try formatTokenLocation(allocator, actual_tok);
        defer allocator.free(loc);

        if (opts.customUserDescription.len > 0) {
            return try std.fmt.allocPrint(
                allocator,
                "Expecting: {s}\nbut found: '{s}'{s}",
                .{ opts.customUserDescription, actual_desc, loc },
            );
        }

        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(allocator);
        try buf.appendSlice(allocator, "Expecting: one of these possible Token sequences:\n");

        let alt_idx: usize = 0;
        let seq_num: usize = 1;
        while (alt_idx < opts.expectedPathsPerAlt.len) : (alt_idx += 1) {
            const alt_paths = opts.expectedPathsPerAlt[alt_idx];
            for (p of alt_paths) {
                const prefix = try std.fmt.allocPrint(allocator, "  {d}. ", .{seq_num});
                defer allocator.free(prefix);
                try buf.appendSlice(allocator, prefix);
                try formatTokenPath(allocator, *buf, &p);
                try buf.append(allocator, '\n');
                seq_num += 1;
            }
        }

        const tail = try std.fmt.allocPrint(
            allocator,
            "but found: '{s}'{s}",
            .{ actual_desc, loc },
        );
        defer allocator.free(tail);
        try buf.appendSlice(allocator, tail);
        return try buf.toOwnedSlice(allocator);
    }

    static fn buildEarlyExitMessage(
        allocator: std.mem.Allocator,
        opts: EarlyExitMessageOpts,
    ): string! {
        const actual_tok = if (opts.actual.len > 0) opts.actual[0] else IToken{ tokenTypeIdx: EOF_TOKEN_IDX, tokenTypeName: "EOF" };
        const actual_desc = if (actual_tok.isEOF()) "EOF" else truncateTokenImage(actual_tok.image, 40);
        const loc = try formatTokenLocation(allocator, actual_tok);
        defer allocator.free(loc);

        if (opts.customUserDescription.len > 0) {
            return try std.fmt.allocPrint(
                allocator,
                "Expecting: expecting at least one iteration which starts with one of these possible Token sequences::\n  {s}\nbut found: '{s}'{s}",
                .{ opts.customUserDescription, actual_desc, loc },
            );
        }

        const expected_str = try formatExpectedPaths(allocator, opts.expectedIterationPaths);
        defer allocator.free(expected_str);
        return try std.fmt.allocPrint(
            allocator,
            "Expecting: expecting at least one iteration which starts with one of these possible Token sequences::\n  {s}\nbut found: '{s}'{s}",
            .{ expected_str, actual_desc, loc },
        );
    }

    static fn buildNotAllInputParsedMessage(
        allocator: std.mem.Allocator,
        opts: NotAllInputParsedMessageOpts,
    ): string! {
        const desc = if (opts.firstRedundant.isEOF())
            "EOF"
        else
            truncateTokenImage(opts.firstRedundant.image, 40);
        const loc = try formatTokenLocation(allocator, opts.firstRedundant);
        defer allocator.free(loc);
        return try std.fmt.allocPrint(
            allocator,
            "Redundant input, expecting EOF but found: {s}{s}",
            .{ desc, loc },
        );
    }
}

/// Alias matching upstream `defaultParserErrorProvider`.
pub const defaultParserErrorProvider = DefaultParserErrorProvider;
