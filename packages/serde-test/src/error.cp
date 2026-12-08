// SerdeTestError types for serde-test serialization and deserialization assertions.
// Mirrors crates.io/serde_test src/error.rs.

const std = @import("std");
import { Token, formatToken } from "./token.cp";

pub enum ErrorKind {
    None,
    Custom,
    UnexpectedToken,
    EndOfTokens,
    TokenMismatch,
    RemainingTokens,
    ExpectedError,
    ErrorMismatch,
    ValueMismatch,
    InvalidStructure,
}

pub const SerdeError = error{
    Custom,
    UnexpectedToken,
    EndOfTokens,
    TokenMismatch,
    RemainingTokens,
    ExpectedError,
    ErrorMismatch,
    ValueMismatch,
    InvalidStructure,
};

/// Rich error value storing both error kind and formatted diagnostic message without heap allocation.
pub struct SerdeTestError {
    pub kind: ErrorKind;
    buf: [512]u8;
    len: usize;

    pub static fn ok(): SerdeTestError {
        return SerdeTestError{
            .kind = .None,
            .buf = undefined,
            .len = 0,
        };
    }

    pub static fn custom(msg: string): SerdeTestError {
        let e = SerdeTestError{
            .kind = .Custom,
            .buf = undefined,
            .len = 0,
        };
        e.setMessage(msg);
        return e;
    }

    pub static fn withKind(kind: ErrorKind, msg: string): SerdeTestError {
        let e = SerdeTestError{
            .kind = kind,
            .buf = undefined,
            .len = 0,
        };
        e.setMessage(msg);
        return e;
    }

    pub fn setMessage(*_, msg: string) {
        const n = @min(msg.len, _.buf.len);
        std.mem.copyForwards(u8, _.buf[0..n], msg[0..n]);
        _.len = n;
    }

    pub fn message(): string {
        return _.buf[0.._.len];
    }

    pub fn isOk(): bool {
        return _.kind == .None;
    }

    pub fn isErr(): bool {
        return _.kind != .None;
    }

    pub fn eqlStr(other: string): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn contains(needle: string): bool {
        return std.mem.indexOf(u8, _.buf[0.._.len], needle) != null;
    }

    pub static fn endOfTokens(): SerdeTestError {
        return SerdeTestError.withKind(.EndOfTokens, "ran out of tokens to deserialize");
    }

    pub static fn unexpectedToken(tok: Token): SerdeTestError {
        let e = SerdeTestError{
            .kind = .UnexpectedToken,
            .buf = undefined,
            .len = 0,
        };
        let tmp: [256]u8 = undefined;
        const ts = formatToken(tok, &tmp);
        const s = std.fmt.bufPrint(&e.buf, "deserialization did not expect this token: {s}", .{ts}) catch "deserialization did not expect this token";
        e.len = s.len;
        return e;
    }

    pub static fn expectedDifferent(expected: Token, actual: string): SerdeTestError {
        let e = SerdeTestError{
            .kind = .TokenMismatch,
            .buf = undefined,
            .len = 0,
        };
        let tmp: [256]u8 = undefined;
        const es = formatToken(expected, &tmp);
        const s = std.fmt.bufPrint(&e.buf, "expected Token::{s} but serialized as {s}", .{ es, actual }) catch "token mismatch during serialization";
        e.len = s.len;
        return e;
    }

    pub static fn expectedEndButSerialized(actual: string): SerdeTestError {
        let e = SerdeTestError{
            .kind = .EndOfTokens,
            .buf = undefined,
            .len = 0,
        };
        const s = std.fmt.bufPrint(&e.buf, "expected end of tokens, but {s} was serialized", .{actual}) catch "expected end of tokens";
        e.len = s.len;
        return e;
    }

    pub static fn deExpectedDifferent(actual: Token, wanted: Token): SerdeTestError {
        let e = SerdeTestError{
            .kind = .TokenMismatch,
            .buf = undefined,
            .len = 0,
        };
        let t1: [192]u8 = undefined;
        let t2: [192]u8 = undefined;
        const s1 = formatToken(actual, &t1);
        const s2 = formatToken(wanted, &t2);
        const s = std.fmt.bufPrint(&e.buf, "expected Token::{s} but deserialization wants Token::{s}", .{ s1, s2 }) catch "token mismatch during deserialization";
        e.len = s.len;
        return e;
    }

    pub static fn deEndOfTokensWanting(wanted: Token): SerdeTestError {
        let e = SerdeTestError{
            .kind = .EndOfTokens,
            .buf = undefined,
            .len = 0,
        };
        let t1: [192]u8 = undefined;
        const s1 = formatToken(wanted, &t1);
        const s = std.fmt.bufPrint(&e.buf, "end of tokens but deserialization wants Token::{s}", .{s1}) catch "end of tokens";
        e.len = s.len;
        return e;
    }

    pub static fn remainingTokens(count: usize): SerdeTestError {
        let e = SerdeTestError{
            .kind = .RemainingTokens,
            .buf = undefined,
            .len = 0,
        };
        const s = std.fmt.bufPrint(&e.buf, "{d} tokens remaining after serialization/deserialization", .{count}) catch "tokens remaining";
        e.len = s.len;
        return e;
    }
}
