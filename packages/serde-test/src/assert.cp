// High-level assertion functions and token stream validation for serde-test.
// Mirrors crates.io/serde_test src/assert.rs.

const std = @import("std");
import { Token, tokenEql, tokensEql, formatToken } from "./token.cp";
import { SerdeTestError, ErrorKind, SerdeError } from "./error.cp";
import { Serializer } from "./ser.cp";
import { Deserializer } from "./de.cp";
import { ConfigureMode } from "./configure.cp";

/// Detailed outcome of a token assertion check (non-panicking variant for structured inspection).
pub struct AssertOutcome {
    pub ok: bool;
    pub err: SerdeTestError;
    pub remaining: usize;

    pub static fn success(): AssertOutcome {
        return AssertOutcome{
            .ok = true,
            .err = SerdeTestError.ok(),
            .remaining = 0,
        };
    }

    pub static fn failure(err: SerdeTestError, remaining: usize): AssertOutcome {
        return AssertOutcome{
            .ok = false,
            .err = err,
            .remaining = remaining,
        };
    }
}

/// Checks that `value` serializes to `tokens` and deserializes back to an equal value.
pub fn checkTokens(comptime T: type, value: T, tokens: []const Token): AssertOutcome {
    const serRes = checkSerTokens(T, value, tokens);
    if (!serRes.ok) {
        return serRes;
    }
    return checkDeTokens(T, value, tokens);
}

/// Checks that `value` serializes to `tokens` under a specific ConfigureMode.
pub fn checkSerTokensMode(comptime T: type, value: T, tokens: []const Token, mode: ConfigureMode): AssertOutcome {
    const hr = switch (mode) {
        .Default => true,
        .Readable => true,
        .Compact => false,
    };
    let ser = Serializer.initWithMode(tokens, hr);
    value.serialize(&ser) catch {
        return AssertOutcome.failure(ser.lastError, ser.remaining());
    };
    if (ser.remaining() > 0) {
        return AssertOutcome.failure(SerdeTestError.remainingTokens(ser.remaining()), ser.remaining());
    }
    return AssertOutcome.success();
}

/// Checks that `value` serializes to `tokens`.
pub fn checkSerTokens(comptime T: type, value: T, tokens: []const Token): AssertOutcome {
    return checkSerTokensMode(T, value, tokens, .Default);
}

/// Checks that serializing `value` produces `tokens` and then fails with `expectedError`.
pub fn checkSerTokensError(comptime T: type, value: T, tokens: []const Token, expectedError: string): AssertOutcome {
    let ser = Serializer.init(tokens);
    value.serialize(&ser) catch {
        if (!ser.lastError.eqlStr(expectedError)) {
            let e = SerdeTestError.withKind(.ErrorMismatch, "serialization error mismatch");
            let buf: [512]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "expected error \"{s}\" but got \"{s}\"", .{ expectedError, ser.lastError.message() }) catch "error mismatch";
            e.setMessage(s);
            return AssertOutcome.failure(e, ser.remaining());
        }
        if (ser.remaining() > 0) {
            return AssertOutcome.failure(SerdeTestError.remainingTokens(ser.remaining()), ser.remaining());
        }
        return AssertOutcome.success();
    };
    return AssertOutcome.failure(SerdeTestError.withKind(.ExpectedError, "expected serialization to fail, but it succeeded"), ser.remaining());
}

/// Checks that `tokens` deserialize into a value equal to `expected` under a ConfigureMode.
pub fn checkDeTokensMode(comptime T: type, expected: T, tokens: []const Token, mode: ConfigureMode): AssertOutcome {
    const hr = switch (mode) {
        .Default => true,
        .Readable => true,
        .Compact => false,
    };
    let de = Deserializer.initWithMode(tokens, hr);
    const actual = T.deserialize(&de) catch {
        return AssertOutcome.failure(de.lastError, de.remaining());
    };
    if (de.remaining() > 0) {
        return AssertOutcome.failure(SerdeTestError.remainingTokens(de.remaining()), de.remaining());
    }
    const equal = if (@hasDecl(T, "eql")) actual.eql(expected) else std.meta.eql(actual, expected);
    if (!equal) {
        return AssertOutcome.failure(SerdeTestError.withKind(.ValueMismatch, "deserialized value did not equal expected value"), 0);
    }
    return AssertOutcome.success();
}

/// Checks that `tokens` deserialize into a value equal to `expected`.
pub fn checkDeTokens(comptime T: type, expected: T, tokens: []const Token): AssertOutcome {
    return checkDeTokensMode(T, expected, tokens, .Default);
}

/// Checks that deserializing `tokens` as `T` fails with `expectedError`.
pub fn checkDeTokensError(comptime T: type, tokens: []const Token, expectedError: string): AssertOutcome {
    let de = Deserializer.init(tokens);
    * = T.deserialize(&de) catch {
        if (!de.lastError.eqlStr(expectedError)) {
            let e = SerdeTestError.withKind(.ErrorMismatch, "deserialization error mismatch");
            let buf: [512]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "expected error \"{s}\" but got \"{s}\"", .{ expectedError, de.lastError.message() }) catch "error mismatch";
            e.setMessage(s);
            return AssertOutcome.failure(e, de.remaining());
        }
        if (de.remaining() > 0) {
            return AssertOutcome.failure(SerdeTestError.remainingTokens(de.remaining()), de.remaining());
        }
        return AssertOutcome.success();
    };
    return AssertOutcome.failure(SerdeTestError.withKind(.ExpectedError, "expected deserialization to fail, but it succeeded"), de.remaining());
}

/// Asserts that `value` serializes to and deserializes from `tokens`, returning an error on failure.
pub fn assertTokens(comptime T: type, value: T, tokens: []const Token): !void {
    const res = checkTokens(T, value, tokens);
    if (!res.ok) {
        return kindToError(res.err.kind);
    }
}

/// Asserts that `value` serializes to `tokens`.
pub fn assertSerTokens(comptime T: type, value: T, tokens: []const Token): !void {
    const res = checkSerTokens(T, value, tokens);
    if (!res.ok) {
        return kindToError(res.err.kind);
    }
}

/// Asserts that serializing `value` fails with `expectedError` after matching `tokens`.
pub fn assertSerTokensError(comptime T: type, value: T, tokens: []const Token, expectedError: string): !void {
    const res = checkSerTokensError(T, value, tokens, expectedError);
    if (!res.ok) {
        return kindToError(res.err.kind);
    }
}

/// Asserts that `tokens` deserialize to `expected`.
pub fn assertDeTokens(comptime T: type, expected: T, tokens: []const Token): !void {
    const res = checkDeTokens(T, expected, tokens);
    if (!res.ok) {
        return kindToError(res.err.kind);
    }
}

/// Asserts that deserializing `tokens` fails with `expectedError`.
pub fn assertDeTokensError(comptime T: type, tokens: []const Token, expectedError: string): !void {
    const res = checkDeTokensError(T, tokens, expectedError);
    if (!res.ok) {
        return kindToError(res.err.kind);
    }
}

/// Asserts tokens in Readable mode (`isHumanReadable() == true`).
pub fn assertTokensReadable(comptime T: type, value: T, tokens: []const Token): !void {
    const s = checkSerTokensMode(T, value, tokens, .Readable);
    if (!s.ok) {
        return kindToError(s.err.kind);
    }
    const d = checkDeTokensMode(T, value, tokens, .Readable);
    if (!d.ok) {
        return kindToError(d.err.kind);
    }
}

/// Asserts tokens in Compact mode (`isHumanReadable() == false`).
pub fn assertTokensCompact(comptime T: type, value: T, tokens: []const Token): !void {
    const s = checkSerTokensMode(T, value, tokens, .Compact);
    if (!s.ok) {
        return kindToError(s.err.kind);
    }
    const d = checkDeTokensMode(T, value, tokens, .Compact);
    if (!d.ok) {
        return kindToError(d.err.kind);
    }
}

/// Result of comparing two token slices for the first mismatching index.
pub struct TokenDiff {
    pub equal: bool;
    pub index: usize;
    pub expectedLen: usize;
    pub actualLen: usize;
}

/// Compares two token slices and reports the first index where they differ.
pub fn diffTokens(expected: []const Token, actual: []const Token): TokenDiff {
    const minLen = @min(expected.len, actual.len);
    let i: usize = 0;
    while (i < minLen) : (i += 1) {
        if (!tokenEql(expected[i], actual[i])) {
            return TokenDiff{
                .equal = false,
                .index = i,
                .expectedLen = expected.len,
                .actualLen = actual.len,
            };
        }
    }
    if (expected.len != actual.len) {
        return TokenDiff{
            .equal = false,
            .index = minLen,
            .expectedLen = expected.len,
            .actualLen = actual.len,
        };
    }
    return TokenDiff{
        .equal = true,
        .index = expected.len,
        .expectedLen = expected.len,
        .actualLen = actual.len,
    };
}

/// Formats a human-readable diff summary between two token slices.
pub fn formatTokenDiff(expected: []const Token, actual: []const Token, buf: []u8): string {
    const diff = diffTokens(expected, actual);
    if (diff.equal) {
        return std.fmt.bufPrint(buf, "tokens match ({d} tokens)", .{expected.len}) catch "tokens match";
    }
    if (diff.index < expected.len and diff.index < actual.len) {
        let t1: [160]u8 = undefined;
        let t2: [160]u8 = undefined;
        const s1 = formatToken(expected[diff.index], &t1);
        const s2 = formatToken(actual[diff.index], &t2);
        return std.fmt.bufPrint(buf, "mismatch at index {d}: expected {s}, got {s}", .{ diff.index, s1, s2 }) catch "token mismatch";
    }
    return std.fmt.bufPrint(buf, "length mismatch at index {d}: expected {d} tokens, got {d}", .{ diff.index, diff.expectedLen, diff.actualLen }) catch "length mismatch";
}

/// Validates structural balance of a token stream (matching container start/end pairs).
pub fn validateTokenStream(allocator: std.mem.Allocator, tokens: []const Token): !AssertOutcome {
    let stack = std.ArrayListUnmanaged(Token).empty;
    defer stack.deinit(allocator);

    let i: usize = 0;
    while (i < tokens.len) : (i += 1) {
        const tok = tokens[i];
        if (endTok := tok.matchingEnd()) {
            try stack.append(allocator, endTok);
        } else if (tok.isContainerEnd()) {
            if (stack.items.len == 0) {
                return AssertOutcome.failure(SerdeTestError.withKind(.InvalidStructure, "unexpected container end token with empty stack"), tokens.len - i);
            }
            const expectedEnd = stack.pop().?;
            if (!tokenEql(expectedEnd, tok)) {
                return AssertOutcome.failure(SerdeTestError.withKind(.InvalidStructure, "mismatched container end token"), tokens.len - i);
            }
        }
    }
    if (stack.items.len > 0) {
        return AssertOutcome.failure(SerdeTestError.withKind(.InvalidStructure, "unclosed container in token stream"), stack.items.len);
    }
    return AssertOutcome.success();
}

/// Asserts that two token slices are strictly equal.
pub fn assertTokensMatch(expected: []const Token, actual: []const Token): !void {
    if (!tokensEql(expected, actual)) {
        return error.TokenMismatch;
    }
}

fn kindToError(kind: ErrorKind): SerdeError {
    return switch (kind) {
        .None => error.Custom,
        .Custom => error.Custom,
        .UnexpectedToken => error.UnexpectedToken,
        .EndOfTokens => error.EndOfTokens,
        .TokenMismatch => error.TokenMismatch,
        .RemainingTokens => error.RemainingTokens,
        .ExpectedError => error.ExpectedError,
        .ErrorMismatch => error.ErrorMismatch,
        .ValueMismatch => error.ValueMismatch,
        .InvalidStructure => error.InvalidStructure,
    };
}
